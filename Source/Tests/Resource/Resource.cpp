// Copyright (c) 2023-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Graphics/StaticModel.h>
#include <Urho3D/IO/MemoryBuffer.h>
#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Resource/JSONFile.h>
#include <Urho3D/Resource/Localization.h>
#include <Urho3D/Resource/PListFile.h>
#include <Urho3D/Resource/Resource.h>
#include <Urho3D/Resource/XMLFile.h>

namespace Tests
{

namespace
{

template <unsigned N>
InternalResourceFormat GetFormat(
    const char (&buffer)[N], unsigned offset = 0, BinaryMagic binaryMagic = DefaultBinaryMagic)
{
    MemoryBuffer memoryBuffer(buffer, N - 1);
    memoryBuffer.Seek(offset);
    const auto format = PeekResourceFormat(memoryBuffer, binaryMagic);
    CHECK(memoryBuffer.Tell() == offset);
    return format;
}

}

TEST_CASE("InternalResourceFormat is peeked in Deserializer")
{
    CHECK(GetFormat("\0BI") == InternalResourceFormat::Unknown);
    CHECK(GetFormat("X0\3A") == InternalResourceFormat::Unknown);
    CHECK(GetFormat("TEXT") == InternalResourceFormat::Unknown);
    CHECK(GetFormat("{") == InternalResourceFormat::Unknown);
    CHECK(GetFormat("<a>") == InternalResourceFormat::Unknown);

    CHECK(GetFormat("\0BIN") == InternalResourceFormat::Binary);
    CHECK(GetFormat("\0BIN1234") == InternalResourceFormat::Binary);
    CHECK(GetFormat("1234\0BIN1234", 4) == InternalResourceFormat::Binary);
    CHECK(GetFormat("1234\0BOB1234", 4, {{'\0', 'B', 'O', 'B'}}) == InternalResourceFormat::Binary);

    CHECK(GetFormat("{a") == InternalResourceFormat::Json);
    CHECK(GetFormat("{}") == InternalResourceFormat::Json);
    CHECK(GetFormat("{\"a\":1}") == InternalResourceFormat::Json);
    CHECK(GetFormat(" {\"a\":1}") == InternalResourceFormat::Json);
    CHECK(GetFormat("\n {\"a\":1}") == InternalResourceFormat::Json);
    CHECK(GetFormat("\t\n {\"a\":1}") == InternalResourceFormat::Json);
    CHECK(GetFormat("\t\n\r\t\n    {\"a\":1}") == InternalResourceFormat::Json);
    CHECK(GetFormat("1234{}", 4) == InternalResourceFormat::Json);

    CHECK(GetFormat("<a/>") == InternalResourceFormat::Xml);
    CHECK(GetFormat(" <a t=\"1\"></a>") == InternalResourceFormat::Xml);
    CHECK(GetFormat("\n <a t=\"1\"></a>") == InternalResourceFormat::Xml);
    CHECK(GetFormat("\t\n <a t=\"1\"></a>") == InternalResourceFormat::Xml);
    CHECK(GetFormat("\t\n\r\t\n    <a t=\"1\"></a>") == InternalResourceFormat::Xml);
    CHECK(GetFormat("1234<a/>", 4) == InternalResourceFormat::Xml);
}

TEST_CASE("Text resource with a UTF-8 byte order mark is loaded")
{
    CHECK(GetFormat("\xEF\xBB\xBF{}") == InternalResourceFormat::Json);
    CHECK(GetFormat("\xEF\xBB\xBF<a/>") == InternalResourceFormat::Xml);

    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const ea::string text = "\xEF\xBB\xBF{\"a\": 1}";
    MemoryBuffer buffer(text.data(), text.size());
    JSONFile file(context);
    REQUIRE(file.Load(buffer));
    CHECK(file.GetRoot()["a"].GetInt() == 1);
}

TEST_CASE("JSON integers above 32 bits keep their precision")
{
    const ea::string text = "[9007199254740993,18446744073709551615,-9223372036854775808,10000000000]";
    JSONValue value;
    REQUIRE(JSONFile::ParseJSON(text, value, true));
    CHECK(value[0].GetInt64() == 9007199254740993ll);
    CHECK(value[1].GetUInt64() == 18446744073709551615ull);
    CHECK(value[2].GetInt64() == std::numeric_limits<long long>::min());
    CHECK(value[3].GetDouble() == 10000000000.0);
    CHECK(value[0] != JSONValue{9007199254740992ll});
    CHECK(value[3] == JSONValue{10000000000.0});

    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    JSONFile file(context);
    file.GetRoot() = value;
    VectorBuffer buffer;
    REQUIRE(file.Save(buffer));
    buffer.Seek(0);
    JSONFile loadedFile(context);
    REQUIRE(loadedFile.Load(buffer));
    CHECK(loadedFile.GetRoot() == value);
}

TEST_CASE("JSONValue is assigned from its own child")
{
    JSONValue value;
    value["a"].Push("text");
    value = value["a"];
    REQUIRE(value.IsArray());
    CHECK(value[0].GetString() == "text");

    value = value[0].GetString();
    CHECK(value.GetString() == "text");

    value = ea::as_const(value);
    CHECK(value.GetString() == "text");
}

TEST_CASE("Moved JSONValue leaves a null value")
{
    JSONValue source;
    source["a"].Push("text");

    JSONValue value = ea::move(source);
    CHECK(source.IsNull());
    CHECK(value["a"].Size() == 1);

    value = ea::move(value["a"]);
    REQUIRE(value.IsArray());
    CHECK(value[0].GetString() == "text");

    source = ea::move(value);
    CHECK(value.IsNull());
    CHECK(source.Size() == 1);
}

TEST_CASE("JSONFile does not save non-finite numbers")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    JSONFile file(context);
    file.GetRoot().Set("value", std::numeric_limits<float>::quiet_NaN());

    VectorBuffer buffer;
    CHECK_FALSE(file.Save(buffer));
    CHECK(buffer.GetSize() == 0);
    CHECK(file.ToString().empty());
}

TEST_CASE("Localization selects the language of a single language file")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    Localization localization(context);
    JSONValue source;
    source.Set("greeting", "Hello");
    localization.LoadSingleLanguageJSON(source, "en");

    CHECK(localization.GetLanguageIndex() == 0);
    CHECK(localization.Get("greeting") == "Hello");
}

TEST_CASE("XMLElement keeps the precision of floating point numbers")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    XMLFile file(context);
    XMLElement root = file.CreateRoot("root");

    root.SetFloat("float", 1e-7f);
    root.SetDouble("double", 1.0 / 3.0);
    CHECK(root.GetFloat("float") == 1e-7f);
    CHECK(root.GetDouble("double") == 1.0 / 3.0);
}

TEST_CASE("JSONFile reports invalid JSON")
{
    JSONValue value;
    CHECK_FALSE(JSONFile::ParseJSON("{", value, true));
}

TEST_CASE("Const JSONValue index operator does not add keys")
{
    JSONValue value;
    value["a"] = 1;
    CHECK(ea::as_const(value)["b"].IsNull());
    CHECK(value.Size() == 1);
}

TEST_CASE("ResourceRef with an empty name keeps its type")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const ResourceRef ref{"Material"};

    JSONValue json;
    json.SetVariantValue(ref, context);
    CHECK(json.GetVariantValue(VAR_RESOURCEREF).GetResourceRef() == ref);

    XMLFile xmlFile(context);
    XMLElement element = xmlFile.CreateRoot("root");
    element.SetResourceRef(ref);
    CHECK(element.GetResourceRef() == ref);
}

TEST_CASE("ResourceRef values are saved in JSON variant maps")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const ResourceRef ref{"Material", "a.xml"};

    JSONValue json;
    json.SetVariantMap({{StringHash{"key"}, ref}}, context);
    CHECK(json.GetVariantMap().begin()->second.GetResourceRef() == ref);

    JSONValue stringJson;
    stringJson.SetStringVariantMap({{"key", ref}}, context);
    CHECK(stringJson.GetStringVariantMap()["key"].GetResourceRef() == ref);
}

TEST_CASE("PList values of a bad string are zero")
{
    const PListValue value{ea::string{"bad"}};
    CHECK(value.GetIntRect() == IntRect::ZERO);
    CHECK(value.GetIntVector2() == IntVector2::ZERO);
    CHECK(value.GetIntVector3() == IntVector3::ZERO);
}

TEST_CASE("XPath query evaluates to a string")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    XMLFile xmlFile(context);
    REQUIRE(xmlFile.FromString("<root value=\"a string that is longer than the small buffer\"/>"));
    const XPathQuery query{"string(@value)"};
    CHECK(query.EvaluateToString(xmlFile.GetRoot()) == "a string that is longer than the small buffer");
    CHECK(XPathQuery{"string(@other)"}.EvaluateToString(xmlFile.GetRoot()).empty());
}

TEST_CASE("Empty XPath query selects nothing")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    XMLFile xmlFile(context);
    const XMLElement root = xmlFile.CreateRoot("root");
    CHECK_FALSE(root.SelectSinglePrepared(XPathQuery{}));
    CHECK(root.SelectPrepared(XPathQuery{}).Empty());
}

TEST_CASE("Custom values are loaded from XML variants")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    auto object = MakeShared<StaticModel>(context);
    object->SetCastShadows(true);

    XMLFile xmlFile(context);
    XMLElement element = xmlFile.CreateRoot("root");
    REQUIRE(element.SetVariantVector({MakeCustomValue(SharedPtr<Serializable>(object))}));

    const VariantVector values = element.GetVariantVector();
    REQUIRE(values.size() == 1);
    REQUIRE(values[0].GetType() == VAR_CUSTOM);
    const auto loaded = values[0].GetCustom<SharedPtr<Serializable>>();
    REQUIRE(loaded);
    CHECK(static_cast<StaticModel*>(loaded.Get())->GetCastShadows());

    // Image is not Serializable
    element.GetChild("variant").SetAttribute("type", "Image");
    CHECK_FALSE(element.GetChild("variant").GetVariant().GetCustom<SharedPtr<Serializable>>());

    JSONValue json;
    json.Set("type", "Image");
    CHECK_FALSE(json.GetVariantValue(VAR_CUSTOM, context).GetCustom<SharedPtr<Serializable>>());
}

TEST_CASE("XML patch prepends into an empty element")
{
    const auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    XMLFile xmlFile(context);
    XMLFile patch(context);
    REQUIRE(xmlFile.FromString("<root/>"));
    REQUIRE(patch.FromString("<patch><add sel=\"/root\" pos=\"prepend\"><a/><b/></add></patch>"));
    xmlFile.Patch(&patch);

    const XMLElement first = xmlFile.GetRoot().GetChild();
    CHECK(first.GetName() == "a");
    CHECK(first.GetNext().GetName() == "b");
}

} // namespace Tests
