// Copyright (c) 2017-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../Core/SettingsManager.h"

#include <Urho3D/IO/ArchiveSerialization.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/IO/TemporaryFile.h>
#include <Urho3D/IO/VectorBuffer.h>
#include <Urho3D/Resource/JSONFile.h>

namespace Urho3D
{

namespace
{

ea::pair<ea::string_view, ea::string_view> GetPathAndSection(ea::string_view uniqueName)
{
    const auto colonIndex = uniqueName.find_first_of(':');
    if (colonIndex == ea::string_view::npos)
        return {uniqueName, ea::string_view()};
    return {uniqueName.substr(0, colonIndex), uniqueName.substr(colonIndex + 1)};
}

}

SettingsPage::SettingsPage(Context* context)
    : Object(context)
{
}

SettingsManager::SettingsManager(Context* context)
    : Object(context)
{
}

void SettingsManager::SerializeInBlock(Archive& archive)
{
    for (const auto& [key, page] : sortedPages_)
    {
        if (page->IsSerializable())
            SerializeOptionalValue(archive, key.c_str(), *page, AlwaysSerialize{});
    }
}

bool SettingsManager::LoadFile(const ea::string& fileName)
{
    auto jsonFile = MakeShared<JSONFile>(context_);
    if (!jsonFile->LoadFile(fileName))
        return false;

    jsonFile->LoadObject("Settings", *this);
    return true;
}

void SettingsManager::SaveFile(const ea::string& fileName) const
{
    auto jsonFile = MakeShared<JSONFile>(context_);
    if (!jsonFile->SaveObject("Settings", *this))
        return;

    // Keep the settings of pages that are not registered now, for example pages of a plugin
    JSONFile oldFile(context_);
    if (GetSubsystem<FileSystem>()->FileExists(fileName) && oldFile.LoadFile(fileName))
    {
        for (const auto& [key, value] : oldFile.GetRoot().GetObject())
        {
            if (!sortedPages_.contains(key))
                jsonFile->GetRoot().Set(key, value);
        }
    }

    VectorBuffer buffer;
    if (!jsonFile->Save(buffer) || !WriteFileThroughTemporary(context_, fileName, buffer.GetBuffer()))
        URHO3D_LOGERROR("Cannot write '{}'", fileName);
}

void SettingsManager::AddPage(SharedPtr<SettingsPage> page)
{
    pages_.push_back(page);

    const ea::string& name = page->GetUniqueName();
    const auto [path, section] = GetPathAndSection(name);

    sortedPages_[name] = page;
    InsertPageInGroup(rootGroup_, path, page, section);
}

SettingsPage* SettingsManager::FindPage(const ea::string& key) const
{
    const auto iter = sortedPages_.find(key);
    return iter != sortedPages_.end() ? iter->second : nullptr;
}

void SettingsManager::InsertPageInGroup(SettingsPageGroup& parentGroup, ea::string_view path,
    const SharedPtr<SettingsPage>& page, ea::string_view section)
{
    const auto dotIndex = path.find_first_of('.');
    const bool isLeaf = dotIndex == ea::string_view::npos;
    const ea::string childName{isLeaf ? path : path.substr(0, dotIndex)};

    auto& childGroup = parentGroup.children_[childName];
    if (!childGroup)
        childGroup = ea::make_unique<SettingsPageGroup>();

    if (isLeaf)
        childGroup->pages_.emplace(ea::string(section), page);
    else
        InsertPageInGroup(*childGroup, path.substr(dotIndex + 1), page, section);
}

}
