"""Compile the MIDI bench adapter with the local Ninja processor-test build."""
import shlex
import subprocess
import sys
from pathlib import Path

build = Path(sys.argv[1]).resolve()
ninja = sys.argv[2] if len(sys.argv) > 2 else 'ninja'
out = Path(__file__).resolve().parent
object_file = 'CMakeFiles/khord_processor_tests.dir/Tests/PerformanceProcessorTests.cpp.o'
commands = subprocess.check_output([ninja, '-t', 'commands', 'khord_processor_tests'], cwd=build, text=True)
compile_line = next(line for line in commands.splitlines() if f' -MT {object_file} ' in line)
link_line = next(line for line in commands.splitlines() if ' -o khord_processor_tests ' in line)
compile_args = shlex.split(compile_line)
compile_args[compile_args.index('-MT') + 1] = str(out / 'render.o')
compile_args[compile_args.index('-MF') + 1] = str(out / 'render.o.d')
compile_args[compile_args.index('-o') + 1] = str(out / 'render.o')
compile_args[compile_args.index('-c') + 1] = str(out / 'render.cpp')
subprocess.run(compile_args, cwd=build, check=True)
link_args = shlex.split(link_line.removeprefix(': && ').removesuffix(' && :'))
link_args[link_args.index(object_file)] = str(out / 'render.o')
link_args[link_args.index('-o') + 1] = str(out / 'render')
subprocess.run(link_args, cwd=build, check=True)
