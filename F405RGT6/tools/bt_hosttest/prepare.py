"""Compile the production TIM2 handler into the host integration test."""
from pathlib import Path
import sys

firmware = Path(__file__).resolve().parents[2]
source = (firmware / "Core/Src/stm32f4xx_it.c").read_text(encoding="utf-8-sig")
start = source.index("void TIM2_IRQHandler(void)")
end = source.index("{", start) + 1
depth = 1
while depth:
    if source[end] == "{":
        depth += 1
    elif source[end] == "}":
        depth -= 1
    end += 1
output = Path(sys.argv[1]).resolve()
output.mkdir(parents=True, exist_ok=True)
(output / "tim2_irq_under_test.h").write_text(source[start:end], encoding="utf-8")
positioning = (firmware / "Core/Src/limit.c").read_text(encoding="utf-8-sig")
start = positioning.index("static int goto_point_fail(void)")
(output / "position_under_test.h").write_text(positioning[start:], encoding="utf-8")
