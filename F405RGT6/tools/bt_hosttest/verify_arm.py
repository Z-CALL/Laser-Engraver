"""GCC compile/link check of the Keil target. Does not flash the device."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import sys
import re
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[2]
output = root.parent / ".build-bt" / "firmware"
if "--motion-disabled" in sys.argv[2:]: output = output / "motion-disabled"
output.mkdir(parents=True, exist_ok=True)
compiler = Path(sys.argv[1])
project = root / "MDK-ARM" / "JiGuang.uvprojx"
tree = ET.parse(project)
sources = []
for entry in tree.findall(".//File"):
    if entry.findtext("FileType") == "1":
        path = (project.parent / entry.findtext("FilePath").replace("\\", "/")).resolve()
        if path not in sources:
            sources.append(path)
flags = ["-mcpu=cortex-m4", "-mthumb", "-mfpu=fpv4-sp-d16", "-mfloat-abi=softfp",
         "-std=gnu99", "-Os", "-ffunction-sections", "-fdata-sections",
         "-DUSE_HAL_DRIVER", "-DSTM32F405xx"]
if "--motion-disabled" in sys.argv[2:]:
    override = output / "configure-motion-disabled.h"
    source = (root / "Core/Inc/configure.h").read_text(encoding="utf-8-sig")
    source, count = re.subn(r"(#define\s+MOTION_PROFILE_ENABLE\s+)1\b", r"\g<1>0", source)
    if count != 1: raise SystemExit("Motion feature switch not found")
    override.write_text('#include <stdint.h>\n' + source, encoding="utf-8")
    flags += ["-include", str(override)]
for path in ("Core/Inc", "Drivers/STM32F4xx_HAL_Driver/Inc",
             "Drivers/STM32F4xx_HAL_Driver/Inc/Legacy", "Drivers/CMSIS/Include",
             "Drivers/CMSIS/Device/ST/STM32F4xx/Include"):
    flags += ["-I" + str(root / path)]

def compile_one(item):
    index, source = item
    obj = output / f"{index:03}_{source.stem}.o"
    result = subprocess.run([str(compiler), *flags, "-c", str(source), "-o", str(obj)],
                            capture_output=True, text=True)
    return result, obj

with ThreadPoolExecutor(max_workers=4) as pool:
    results = list(pool.map(compile_one, enumerate(sources)))
diagnostics = "".join(result.stdout + result.stderr for result, _ in results)
(output / "compile.log").write_text(diagnostics, encoding="utf-8")
if any(result.returncode for result, _ in results):
    print(diagnostics)
    raise SystemExit("ARM compile failed")
startup = root / "Drivers/CMSIS/Device/ST/STM32F4xx/Source/Templates/gcc/startup_stm32f405xx.s"
startup_obj = output / "startup.o"
subprocess.run([str(compiler), *flags, "-c", str(startup), "-o", str(startup_obj)], check=True)
linker = output / "verify.ld"
linker.write_text("""
ENTRY(Reset_Handler)
MEMORY { FLASH(rx): ORIGIN = 0x08000000, LENGTH = 1024K
         RAM(rwx): ORIGIN = 0x20000000, LENGTH = 128K }
_estack = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS {
 .isr_vector : { KEEP(*(.isr_vector)) } > FLASH
 .text : { *(.text*) *(.rodata*) KEEP(*(.init)) KEEP(*(.fini)) } > FLASH
 .ARM.extab : { *(.ARM.extab*) } > FLASH
 .ARM.exidx : { __exidx_start = .; *(.ARM.exidx*) __exidx_end = .; } > FLASH
 .preinit_array : { PROVIDE_HIDDEN(__preinit_array_start = .);
    KEEP(*(.preinit_array*)) PROVIDE_HIDDEN(__preinit_array_end = .); } > FLASH
 .init_array : { PROVIDE_HIDDEN(__init_array_start = .);
    KEEP(*(SORT(.init_array.*))) KEEP(*(.init_array*))
    PROVIDE_HIDDEN(__init_array_end = .); } > FLASH
 .fini_array : { PROVIDE_HIDDEN(__fini_array_start = .);
    KEEP(*(.fini_array*)) PROVIDE_HIDDEN(__fini_array_end = .); } > FLASH
 .data : { . = ALIGN(4); _sdata = .; *(.data*) . = ALIGN(4); _edata = .; } > RAM AT> FLASH
 _sidata = LOADADDR(.data);
 .bss : { . = ALIGN(4); _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
 end = .; _end = .;
 ASSERT(_end + 4096 <= _estack, "Insufficient stack/heap space")
}
""", encoding="ascii")
elf = output / "bluetooth-verify.elf"
command = [str(compiler), *flags, "--specs=nano.specs", "--specs=nosys.specs",
           "-Wl,--gc-sections", "-Wl,-Map=" + str(output / "bluetooth-verify.map"),
           "-T", str(linker), *[str(obj) for _, obj in results], str(startup_obj),
           "-o", str(elf)]
result = subprocess.run(command, capture_output=True, text=True)
(output / "link.log").write_text(result.stdout + result.stderr, encoding="utf-8")
if result.returncode:
    print(result.stdout + result.stderr)
    raise SystemExit("ARM link failed")
print(f"PASS: compiled {len(sources)} production C files and linked STM32F405 ELF")
subprocess.run([str(compiler.with_name("arm-none-eabi-size.exe")), str(elf)], check=True)
