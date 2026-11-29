# SPDX-License-Identifier: MIT
# PlatformIO post script: writes DualMesh's own name and version into the app description
# (esp_app_desc_t, section .flash.appdesc) of firmware.elf right after linking, before the .bin is
# made. Arduino-ESP32 2.0.14 ships a prebuilt description where every app is called
# "arduino-lib-builder" with the IDF version as its version, so a .bin cannot tell what it is.
# With this, esptool image_info, a launcher and our own OTA can see "DualMesh" and "0.1.8".
#
# Fields (ESP-IDF 4.4 esp_app_desc_t): magic 0xABCD5432 at 0, version[32] at 16,
# project_name[32] at 48, time[16] at 80, date[16] at 96. The image checksum and SHA-256 are
# computed afterwards by esptool elf2image, so they stay correct.
import os
import re
import struct
import time

Import("env")  # noqa: F821  (SCons)

PROJECT_NAME = "DualMesh"
MAGIC = 0xABCD5432


def fw_version(root):
    with open(os.path.join(root, "src", "version.h"), encoding="utf-8") as f:
        m = re.search(r'#define\s+DM_FW_VERSION\s+"([^"]+)"', f.read())
    return m.group(1) if m else "0.0.0"


def appdesc_offset(data):
    """File offset of the .flash.appdesc section in a 32-bit little-endian ELF."""
    if data[:4] != b"\x7fELF" or data[4] != 1:
        raise ValueError("not a 32-bit ELF")
    e_shoff, = struct.unpack_from("<I", data, 0x20)
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", data, 0x2E)
    strtab_off = struct.unpack_from("<I", data, e_shoff + e_shstrndx * e_shentsize + 16)[0]
    for i in range(e_shnum):
        sh = e_shoff + i * e_shentsize
        name_off, = struct.unpack_from("<I", data, sh)
        end = data.index(b"\0", strtab_off + name_off)
        if data[strtab_off + name_off:end] == b".flash.appdesc":
            return struct.unpack_from("<I", data, sh + 16)[0]
    raise ValueError(".flash.appdesc not found")


def put(buf, off, size, text):
    raw = text.encode("ascii")[:size - 1]
    buf[off:off + size] = raw + b"\0" * (size - len(raw))


def patch(target, source, env):
    path = str(target[0])
    data = bytearray(open(path, "rb").read())
    off = appdesc_offset(data)
    if struct.unpack_from("<I", data, off)[0] != MAGIC:
        raise ValueError("app description magic not found")
    version = fw_version(env.subst("$PROJECT_DIR"))
    now = time.gmtime()
    put(data, off + 16, 32, version)
    put(data, off + 48, 32, PROJECT_NAME)
    put(data, off + 80, 16, time.strftime("%H:%M:%S", now))
    put(data, off + 96, 16, time.strftime("%b %d %Y", now))
    with open(path, "wb") as f:
        f.write(data)
    print("app description: %s %s" % (PROJECT_NAME, version))


env.AddPostAction("$BUILD_DIR/${PROGNAME}.elf", patch)  # noqa: F821
