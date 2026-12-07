#!/usr/bin/env python3
"""Apply PS5 SDK v0.45 and firmware 2.50 compatibility patches to kstuff-ng v1.04."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1] / "third_party" / "kstuff-ng"
makefile = root / "Makefile"
manager = root / "src" / "fpkg" / "fpkg_manager.c"
source = root / "src" / "core" / "r0gdb.c"

mk = makefile.read_text()
original_mk = mk
homebrew = "PS5_HOMEBREW := $(PS5_PAYLOAD_SDK)/target/user/homebrew"
if homebrew not in mk:
    anchor = "KSTUFF_OBS ?= 0\n"
    if anchor not in mk:
        raise SystemExit("kstuff-ng Makefile layout changed: missing KSTUFF_OBS setting")
    mk = mk.replace(anchor, anchor + homebrew + "\n", 1)

match = re.search(r"^CPPFLAGS \+= .*?$", mk, re.MULTILINE)
if not match:
    raise SystemExit("kstuff-ng Makefile layout changed: missing CPPFLAGS")
cppflags = match.group(0)
if "-I$(PS5_HOMEBREW)/include" not in cppflags:
    cppflags = cppflags.replace("CPPFLAGS += ", "CPPFLAGS += -I$(PS5_HOMEBREW)/include ", 1)
if "-DPS5KEK" not in cppflags:
    cppflags += " -DPS5KEK"
mk = mk[:match.start()] + cppflags + mk[match.end():]

if "-L$(PS5_HOMEBREW)/lib" not in mk:
    cpp_end = re.search(r"^CPPFLAGS \+= .*?$", mk, re.MULTILINE)
    if not cpp_end:
        raise SystemExit("kstuff-ng Makefile layout changed: missing CPPFLAGS insertion point")
    pos = cpp_end.end()
    mk = mk[:pos] + "\nLDFLAGS += -L$(PS5_HOMEBREW)/lib" + mk[pos:]

lines = mk.splitlines(keepends=True)
link_index = next((i for i, line in enumerate(lines)
                   if line.startswith("\t$(CC)") and "-o $@" in line), None)
if link_index is None:
    raise SystemExit("kstuff-ng Makefile layout changed: missing kstuff link command")
if "$(LDFLAGS)" not in lines[link_index] and "-L$(PS5_HOMEBREW)/lib" not in lines[link_index]:
    lines[link_index] = lines[link_index].replace("\t$(CC)", "\t$(CC) $(LDFLAGS)", 1)
mk = "".join(lines)
if mk != original_mk:
    makefile.write_text(mk)

fpkg = manager.read_text()
if "static int kstuff_get_secflags(" not in fpkg:
    include_anchor = "#include <ps5/kernel.h>"
    if include_anchor not in fpkg:
        raise SystemExit("kstuff-ng fpkg manager layout changed: missing kernel.h include")
    if "#include <ps5/iommu.h>" not in fpkg:
        fpkg = fpkg.replace(include_anchor, include_anchor + "\n#include <ps5/iommu.h>", 1)
    marker = "static int restore_sleep_security_flag(struct power_monitor_state *monitor)"
    helpers = """/* Match the PS5 SDK security-flag helpers omitted from SDK v0.45 headers. */
static int kstuff_get_secflags(uint32_t *flags)
{
    if(!flags || !KERNEL_ADDRESS_SECURITY_FLAGS)
        return -1;
    return kernel_copyout(KERNEL_ADDRESS_SECURITY_FLAGS, flags, sizeof(*flags));
}

static int kstuff_set_secflags(uint32_t flags)
{
    if(!KERNEL_ADDRESS_SECURITY_FLAGS)
        return -1;
    if(kernel_get_fw_version() < 0x7000000)
        return kernel_copyin(&flags, KERNEL_ADDRESS_SECURITY_FLAGS, sizeof(flags));
    return kernel_iommu_copyin(&flags, KERNEL_ADDRESS_SECURITY_FLAGS, sizeof(flags));
}

"""
    if marker not in fpkg:
        raise SystemExit("kstuff-ng fpkg manager layout changed: missing resume helper")
    fpkg = fpkg.replace(marker, helpers + marker, 1)
else:
    include_anchor = "#include <ps5/kernel.h>"
    if include_anchor not in fpkg:
        raise SystemExit("kstuff-ng fpkg manager layout changed: missing kernel.h include")
    if "#include <ps5/iommu.h>" not in fpkg:
        fpkg = fpkg.replace(include_anchor, include_anchor + "\n#include <ps5/iommu.h>", 1)
    marker = "static int restore_sleep_security_flag(struct power_monitor_state *monitor)"
    helper_start = fpkg.find("static int kstuff_get_secflags(")
    helper_end = fpkg.find(marker, helper_start)
    if helper_start < 0 or helper_end < 0:
        raise SystemExit("kstuff-ng fpkg manager layout changed: malformed security-flag helpers")
    helpers = """static int kstuff_get_secflags(uint32_t *flags)
{
    if(!flags || !KERNEL_ADDRESS_SECURITY_FLAGS)
        return -1;
    return kernel_copyout(KERNEL_ADDRESS_SECURITY_FLAGS, flags, sizeof(*flags));
}

static int kstuff_set_secflags(uint32_t flags)
{
    if(!KERNEL_ADDRESS_SECURITY_FLAGS)
        return -1;
    if(kernel_get_fw_version() < 0x7000000)
        return kernel_copyin(&flags, KERNEL_ADDRESS_SECURITY_FLAGS, sizeof(flags));
    return kernel_iommu_copyin(&flags, KERNEL_ADDRESS_SECURITY_FLAGS, sizeof(flags));
}

"""
    fpkg = fpkg[:helper_start] + helpers + fpkg[helper_end:]
    fpkg = fpkg.replace(
        "/* PS5 Payload SDK v0.45 exposes generic kernel copy helpers only. */",
        "/* Use the SDK IOMMU copy helper for security flags on firmware 7.00+. */",
        1,
    )
fpkg = fpkg.replace("kernel_get_secflags(", "kstuff_get_secflags(")
fpkg = fpkg.replace("kernel_set_secflags(", "kstuff_set_secflags(")
if fpkg != manager.read_text():
    manager.write_text(fpkg)

r0 = source.read_text()
old = "(r0gdb_get_fw_version() >> 16) <= 0x270"
if old in r0:
    r0 = r0.replace(old, "(r0gdb_get_fw_version() >> 16) == 0x250", 1)
elif "(r0gdb_get_fw_version() >> 16) != 0x250" not in r0 and "(r0gdb_get_fw_version() >> 16) == 0x250" not in r0:
    raise SystemExit("kstuff-ng r0gdb firmware anchor block changed")
if r0 != source.read_text():
    source.write_text(r0)
