// Copyright (c) 2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "../CommonUtils.h"

#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/Plugins/DynamicLibrary.h>

#if defined(__linux__) && URHO3D_PLUGINS
#include <elf.h>
#include <link.h>

TEST_CASE("Damaged ELF library with zero symbol size is rejected")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);

    struct
    {
        ElfW(Ehdr) header;
        ElfW(Shdr) sections[2];
        char names[64];
    } image{};

    memcpy(image.header.e_ident, ELFMAG, SELFMAG);
    image.header.e_type = ET_DYN;
    image.header.e_shoff = offsetof(decltype(image), sections);
    image.header.e_shnum = 2;
    image.header.e_shstrndx = 0;
    image.sections[0].sh_type = SHT_STRTAB;
    image.sections[0].sh_offset = offsetof(decltype(image), names);
    image.sections[1].sh_type = SHT_SYMTAB;
    image.sections[1].sh_name = sizeof(".strtab");
    strcpy(image.names, ".strtab");

    const ea::string path = context->GetSubsystem<FileSystem>()->GetTemporaryDir() + "rbfx-test-damaged.so";
    {
        File file(context);
        REQUIRE(file.Open(path, FILE_WRITE));
        REQUIRE(file.Write(&image, sizeof(image)) == sizeof(image));
    }

    CHECK(DynamicLibrary::ReadModuleInformation(context, path) == MODULE_INVALID);
    context->GetSubsystem<FileSystem>()->Delete(path);
}

TEST_CASE("Damaged library header is not a plugin")
{
    auto context = Tests::GetOrCreateContext(Tests::CreateCompleteContext);
    const ea::string fileName = context->GetSubsystem<FileSystem>()->GetTemporaryDir() + "rbfx_test_damaged_header.so";

    // ELF header of a shared object with all offsets and counts out of range
    ea::string elf(sizeof(ElfW(Ehdr)), '\xff');
    elf.replace(0, SELFMAG, ELFMAG);
    const uint16_t type = ET_DYN;
    memcpy(&elf[offsetof(ElfW(Ehdr), e_type)], &type, sizeof(type));

    const ea::string data = GENERATE_COPY(ea::string{}, ea::string{"not a library"}, elf.substr(0, 20), elf);
    {
        File file(context, fileName, FILE_WRITE);
        REQUIRE(file.Write(data.data(), data.size()) == data.size());
    }

    CHECK(DynamicLibrary::ReadModuleInformation(context, fileName) == MODULE_INVALID);
    context->GetSubsystem<FileSystem>()->Delete(fileName);
}
#endif
