// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/Core/VariantCurve.h>
#include <Urho3D/IO/VectorBuffer.h>

namespace
{

struct TestSmallObject
{
    int a_{};
    int b_{};
};

struct TestLargeObject
{
    ea::string a_;
    ea::string b_;
    ea::string c_;
};

} // namespace

TEST_CASE("Variant string is convertable to into integer")
{
    Variant value;

    value = ea::move(Variant{"-42"}.Convert(VAR_INT));
    REQUIRE(value.GetType() == VAR_INT);
    REQUIRE(value.GetInt() == -42);

    value = ea::move(Variant{"-4294967300"}.Convert(VAR_INT64));
    REQUIRE(value.GetType() == VAR_INT64);
    REQUIRE(value.GetInt64() == -4294967300);

    value = ea::move(Variant{"Model;MyModel.mdl"}.Convert(VAR_RESOURCEREF));
    REQUIRE(value.GetType() == VAR_RESOURCEREF);
    REQUIRE(value.GetResourceRef() == ResourceRef{"Model", "MyModel.mdl"});
}

TEST_CASE("Variant is move-assigned")
{
    for (Variant value : {Variant{}, Variant{"12345678901234567890"}, Variant{VariantVector{Variant{10}}}})
    {
        value = ea::move(Variant{10});
        REQUIRE(value.GetType() == VAR_INT);
        REQUIRE(value.GetInt() == 10);

        value = ea::move(Variant{Color::RED});
        REQUIRE(value.GetType() == VAR_COLOR);
        REQUIRE(value.GetColor() == Color::RED);

        value = ea::move(Variant{"smallstring"});
        REQUIRE(value.GetType() == VAR_STRING);
        REQUIRE(value.GetString() == "smallstring");

        value = ea::move(Variant{"12345678901234567890"});
        REQUIRE(value.GetType() == VAR_STRING);
        REQUIRE(value.GetString() == "12345678901234567890");

        value = ea::move(MakeCustomValue(TestSmallObject{10, 20}));
        REQUIRE(value.GetType() == VAR_CUSTOM);
        REQUIRE(value.GetCustomPtr<TestSmallObject>());
        REQUIRE(value.GetCustomPtr<TestSmallObject>()->a_ == 10);
        REQUIRE(value.GetCustomPtr<TestSmallObject>()->b_ == 20);

        value = ea::move(MakeCustomValue(TestLargeObject{"a", "b", "12345678901234567890"}));
        REQUIRE(value.GetType() == VAR_CUSTOM);
        REQUIRE(value.GetCustomPtr<TestLargeObject>());
        REQUIRE(value.GetCustomPtr<TestLargeObject>()->a_ == "a");
        REQUIRE(value.GetCustomPtr<TestLargeObject>()->b_ == "b");
        REQUIRE(value.GetCustomPtr<TestLargeObject>()->c_ == "12345678901234567890");
    }
}

TEST_CASE("Variant is printable")
{
    CHECK(Format("{}", Variant{10}) == "[Int] \"10\"");
    CHECK(Format("{:r}", Variant{10}) == "10");
    CHECK(Format("{}", Variant{"test"}) == "[String] \"test\"");
    CHECK(Format("{:r}", Variant{"test"}) == "test");
    CHECK(Format("{}", Variant{}) == "[None] \"\"");
    CHECK(Format("{:r}", Variant{}) == "");
}

TEST_CASE("Variant buffers with a zero byte are compared in full")
{
    const Variant variant{VariantBuffer{1, 0, 2}};

    CHECK(variant == VariantBuffer{1, 0, 2});
    CHECK_FALSE(variant == VariantBuffer{1, 0, 3});
    CHECK_FALSE(variant == VectorBuffer{VariantBuffer{1, 0, 3}});
    CHECK(Variant{VariantBuffer{}} == VariantBuffer{});
}

TEST_CASE("Empty VariantCurve is sampled as an empty value")
{
    const VariantCurve curve;
    unsigned frameIndex{};

    CHECK(curve.Sample(1.0f) == Variant::EMPTY);
    CHECK(curve.Sample(1.0f, 2.0f, true, frameIndex) == Variant::EMPTY);
}

TEST_CASE("Variant is assigned from its own child")
{
    Variant variant = VariantVector{Variant{VariantVector{Variant{ea::string{"child"}}}}};
    variant = variant.GetVariantVector()[0];
    CHECK(variant == Variant{VariantVector{Variant{ea::string{"child"}}}});

    variant = VariantMap{{StringHash{"key"}, Variant{5}}};
    variant = variant.GetVariantMap().begin()->second;
    CHECK(variant == Variant{5});
}

TEST_CASE("Equal variant maps have equal hashes")
{
    VariantMap first{{"a", 1}, {"b", 2}, {"c", 3}};
    VariantMap second;
    second.rehash(5);
    second["c"] = 3;
    second["b"] = 2;
    second["a"] = 1;

    // The maps must iterate in different orders, otherwise the test proves nothing
    REQUIRE(first.begin()->first != second.begin()->first);
    REQUIRE(Variant(first) == Variant(second));
    CHECK(Variant(first).ToHash() == Variant(second).ToHash());
}

TEST_CASE("Looped VariantCurve blends across the wrap before the first key")
{
    VariantCurve curve;
    curve.AddKeyFrame({0.5f, 10.0f});
    curve.AddKeyFrame({1.0f, 20.0f});

    unsigned frameIndex{};
    // Wrap segment is from 1.0 to 2.0, time 0.2 is at 1.7
    CHECK(curve.Sample(0.2f, 1.5f, true, frameIndex).GetFloat() == Catch::Approx(13.0f));
    CHECK(curve.Sample(1.2f, 1.5f, true, frameIndex).GetFloat() == Catch::Approx(18.0f));
}
