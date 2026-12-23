// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#pragma once

#include "Urho3D/Resource/JSONValue.h"
#include "Urho3D/Resource/XMLFile.h"
#include "Urho3D/Scene/Component.h"
#include "Urho3D/Scene/NodePrefab.h"

namespace Urho3D
{

/// Placeholder for allowing unregistered components to be loaded & saved along with scenes.
/// The data is kept in the format that it was loaded from, attributes are not converted between formats.
class URHO3D_API UnknownComponent : public Component
{
    URHO3D_OBJECT(UnknownComponent, Component);

public:
    /// Construct.
    explicit UnknownComponent(Context* context);

    /// Register object factory.
    /// @nobind
    static void RegisterObject(Context* context);

    /// Load from binary data. Return true if successful.
    bool Load(Deserializer& source) override;
    /// Load from XML data. Return true if successful.
    bool LoadXML(const XMLElement& source) override;
    /// Load from JSON data. Return true if successful.
    bool LoadJSON(const JSONValue& source) override;
    /// Save as binary data. Return true if successful.
    bool Save(Serializer& dest) const override;
    /// Save as XML data. Return true if successful.
    bool SaveXML(XMLElement& dest) const override;
    /// Save as JSON data. Return true if successful.
    bool SaveJSON(JSONValue& dest) const override;

    /// Set type of the replaced component. Name may be empty if only the hash is known.
    void SetOriginalType(const ea::string& typeName, StringHash typeNameHash);
    /// Keep the prefab of the replaced component.
    void SetPrefab(const SerializablePrefab& prefab) { prefab_ = prefab; }
    /// Return type and attributes of the replaced component.
    const SerializablePrefab& GetPrefab() const { return prefab_; }
    /// Return whether there are attributes that cannot be written to a prefab.
    bool HasNonPrefabData() const { return !binaryData_.empty() || xmlData_ || !jsonData_.IsNull(); }
    /// Copy data of another placeholder.
    void CopyData(const UnknownComponent& source);

private:
    SerializablePrefab prefab_;
    ByteVector binaryData_;
    SharedPtr<XMLFile> xmlData_;
    JSONValue jsonData_;
};

}
