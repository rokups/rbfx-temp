// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Core/Context.h"
#include "Urho3D/IO/Deserializer.h"
#include "Urho3D/IO/Log.h"
#include "Urho3D/IO/Serializer.h"
#include "Urho3D/Resource/XMLElement.h"
#include "Urho3D/Resource/JSONValue.h"
#include "Urho3D/Scene/UnknownComponent.h"

#include "Urho3D/DebugNew.h"

namespace Urho3D
{

UnknownComponent::UnknownComponent(Context* context) :
    Component(context)
{
}

void UnknownComponent::RegisterObject(Context* context)
{
    context->AddFactoryReflection<UnknownComponent>();
}

bool UnknownComponent::Load(Deserializer& source)
{
    binaryData_.resize(source.GetSize() - source.GetPosition());
    return source.Read(binaryData_.data(), binaryData_.size()) == binaryData_.size();
}

bool UnknownComponent::LoadXML(const XMLElement& source)
{
    xmlData_ = MakeShared<XMLFile>(context_);
    XMLElement root = xmlData_->CreateRoot("component");
    for (XMLElement child = source.GetChild(); child; child = child.GetNext())
        root.AppendChild(child, true);
    return true;
}

bool UnknownComponent::LoadJSON(const JSONValue& source)
{
    jsonData_ = source;
    return true;
}

bool UnknownComponent::Save(Serializer& dest) const
{
    return dest.WriteStringHash(prefab_.GetTypeNameHash()) && dest.WriteUInt(id_)
        && dest.Write(binaryData_.data(), binaryData_.size()) == binaryData_.size();
}

bool UnknownComponent::SaveXML(XMLElement& dest) const
{
    if (!dest.SetString("type", prefab_.GetTypeName()) || !dest.SetUInt("id", id_))
        return false;

    if (xmlData_)
    {
        for (XMLElement child = xmlData_->GetRoot().GetChild(); child; child = child.GetNext())
            dest.AppendChild(child, true);
    }
    return true;
}

bool UnknownComponent::SaveJSON(JSONValue& dest) const
{
    dest = jsonData_;
    dest.Set("type", prefab_.GetTypeName());
    dest.Set("id", id_);
    return true;
}

void UnknownComponent::SetOriginalType(const ea::string& typeName, StringHash typeNameHash)
{
    if (!typeName.empty())
        prefab_.SetType(typeName);
    else
        prefab_.SetType(typeNameHash);
}

void UnknownComponent::CopyData(const UnknownComponent& source)
{
    prefab_ = source.prefab_;
    binaryData_ = source.binaryData_;
    xmlData_ = source.xmlData_;
    jsonData_ = source.jsonData_;
}

}
