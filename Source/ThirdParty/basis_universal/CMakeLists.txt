#
# Copyright (c) 2026 the rbfx project.
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
# THE SOFTWARE.
#

add_library(basisu_transcoder STATIC transcoder/basisu_transcoder.cpp)
target_link_libraries(basisu_transcoder PUBLIC zstd)
# The headers depend on these definitions, so consumers must see them.
target_compile_definitions(basisu_transcoder PUBLIC BASISU_SUPPORT_SSE=0 BASISD_SUPPORT_KTX2=1 BASISD_SUPPORT_KTX2_ZSTD=1)
target_include_directories(basisu_transcoder SYSTEM PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/transcoder>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/basis_universal>
)
set_target_properties(basisu_transcoder PROPERTIES POSITION_INDEPENDENT_CODE ON)
# Upstream requires this.
if (NOT MSVC)
    target_compile_options(basisu_transcoder PUBLIC -fno-strict-aliasing)
endif ()

install(DIRECTORY transcoder/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/basis_universal
    FILES_MATCHING PATTERN "*.h" PATTERN "*.inl")
install_third_party_libs(basisu_transcoder)

# The encoder is for the tools only. The SDK has its library for EditorLibrary, but not its headers.
if (DESKTOP AND (URHO3D_TOOLS OR URHO3D_EDITOR))
    find_package(Threads REQUIRED)
    add_library(basisu_encoder STATIC
        encoder/basisu_backend.cpp
        encoder/basisu_basis_file.cpp
        encoder/basisu_comp.cpp
        encoder/basisu_enc.cpp
        encoder/basisu_etc.cpp
        encoder/basisu_frontend.cpp
        encoder/basisu_gpu_texture.cpp
        encoder/basisu_pvrtc1_4.cpp
        encoder/basisu_resampler.cpp
        encoder/basisu_resample_filters.cpp
        encoder/basisu_ssim.cpp
        encoder/basisu_uastc_enc.cpp
        encoder/basisu_bc7e_scalar.cpp
        encoder/basisu_dds_export.cpp
        encoder/basisu_bc7enc.cpp
        encoder/jpgd.cpp
        encoder/basisu_kernels_sse.cpp
        encoder/basisu_bc15_spmd.cpp
        encoder/basisu_bc15_spmd_sse.cpp
        encoder/basisu_opencl.cpp
        encoder/pvpngreader.cpp
        encoder/basisu_uastc_hdr_4x4_enc.cpp
        encoder/basisu_astc_hdr_6x6_enc.cpp
        encoder/basisu_astc_hdr_common.cpp
        encoder/basisu_astc_ldr_common.cpp
        encoder/basisu_astc_ldr_encode.cpp
        encoder/basisu_astc_ldr_fencode.cpp
        encoder/basisu_xbc7_encode.cpp
        encoder/3rdparty/android_astc_decomp.cpp
        encoder/basisu_tinyexr.cpp
    )
    target_link_libraries(basisu_encoder PUBLIC basisu_transcoder Threads::Threads)
    target_include_directories(basisu_encoder SYSTEM PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/encoder>)
    set_target_properties(basisu_encoder PROPERTIES POSITION_INDEPENDENT_CODE ON)
    install_third_party_libs(basisu_encoder)
endif ()

return_if_not_tool(basisu)

set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME Tools)

add_executable(basisu basisu_tool.cpp basisu_text_image.cpp)
target_link_libraries(basisu basisu_encoder)
set_target_properties(basisu PROPERTIES FOLDER Tools)

install_third_party_tools(basisu)
