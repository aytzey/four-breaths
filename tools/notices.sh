#!/usr/bin/env bash
# notices.sh > NOTICES.txt   The licenses of what others wrote and Unreal carries into the finished game, from the engine's own folder ($UE); tools/ue.sh pack calls it on ev3070.
# The list comes from: RunUAT.sh ListThirdPartySoftware -project=... "-Target=Nefes|Linux|Shipping"; ask again when the engine or the plugins change. A file that is missing stops the packing.
set -eu; cd "$UE/Engine/Source/ThirdParty/Licenses"; R=../../../Plugins/Runtime/ResonanceAudio/Source/ResonanceAudio/Private/ResonanceAudioLibrary
echo 'Four Breaths uses Unreal® Engine. Inside the engine works software that others wrote. These are its notices and licenses.'
echo; cat NOTICES.txt
while read -r f; do printf '\n\n======== %s ========\n\n' "$(basename "$f" | sed -E 's/[_. -]*(license|LICENSE|License|TXT|txt)\b//g')"; cat "$f"; done <<'X'
Academy Color Encoding System Core Transforms_v2.0.license
ACES_v1.3_LICENSE.txt
AtomicQueue_License.txt
Blake3_License.txt
cacert.pem_License.txt
CityHash_License.txt
Clipper2_LICENSE.txt
CUBEMAPGEN_License.txt
Eigen_v3.4.0.license
FastXML_License.txt
Freetype2.14.1_License.TXT
fTetWild_LICENSE.txt
Geometry3cpp_License.txt
Geometry3Sharp_License.txt
GSL_Guidelines_Support_Library_v4.license
GTEngine_License.txt
Harfbuzz_v12.2.0.license
ICU_v78.1.license
Imath_LICENSE.txt
ISPC_License.txt
JavaScriptCore_Verse.LICENSE
JEMALLOC_License.txt
LastResortFont_License.txt
LeonhardGruenschlossExQMCSequences_License.txt
libcurl_v8.16.0.license
libjpeg-turbo_License.txt
libPNG_v1.6.44_License.txt
Libsamplerate_License.txt
LibTiff_License.txt
ltc-sheen.LICENSE
LZ4_License.txt
MaterialX_LICENSE.txt
MikkTSpace_License.txt
mimalloc_v2.1.2.LICENSE
MsQuic_License.txt
nanosvg_License.txt
nghttp2_v1.64.0.license
Noto_License.txt
OggVorbis1.2.0_License.txt
OpenEXR_License.txt
OpenSSL_License.txt
Opus_v1.5.LICENSE
pm4-bitap.c_V1.0.LICENSE
RapidJSON_v1.1.0.LICENSE
real-time_geometric_glint.LICENSE.txt
Recastv1.4.2_License.txt
ROBOTO_License.txt
SDL3_License.txt
SeparableSSS_License.txt
SQLite_v3.47.1.license
VorbisQualityImprovements_License.txt
Vulkan_License.txt
Vulkan Memory Allocator_v3.1.0-1.license
Xatlas_License.txt
xxHash_License.txt
Zlib_License.txt
Sony Bend Screen Space Shadows.LICENSE
AndroidOpenSourceProject_License.txt
X
while read -r n f; do printf '\n\n======== %s ========\n\n' "${n//_/ }"; case $f in *.h) sed '/^\*\/$/q' "$f";; *) cat "$f";; esac; done <<X
Voro++ ../../Runtime/Experimental/Voronoi/Private/voro++/LICENSE
WebM_and_libvpx ../../../Plugins/Media/WebMMedia/Source/ThirdParty/webm/1.0.0.27/LICENSE.TXT
Resonance_Audio $R/LICENSE
SADIE_database_(Resonance_Audio) $R/third_party/SADIE_hrtf_database/LICENSE
PFFFT $R/third_party/pfft/pffft.h
X
