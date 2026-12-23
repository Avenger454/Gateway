"""Run from any directory. Requires a host C compiler, not ESP-IDF."""
import os,pathlib,subprocess,tempfile
root=pathlib.Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as work:
 exe=pathlib.Path(work)/"test_telemetry"
 subprocess.run([os.environ.get("CC","cc"),"-std=c11","-Wall","-Wextra","-Werror","-pedantic","-I",str(root/"main"),str(root/"tests/test_telemetry.c"),str(root/"main/telemetry.c"),"-lm","-o",str(exe)],check=True)
 subprocess.run([str(exe)],check=True)

# Optional independent checkout of the matching CAN-Simulator branch.
import argparse
parser=argparse.ArgumentParser()
parser.add_argument("--simulator",type=pathlib.Path)
args=parser.parse_args()
if args.simulator:
 with tempfile.TemporaryDirectory() as work:
  exe=pathlib.Path(work)/"test_drive_integration"
  subprocess.run([os.environ.get("CC","cc"),"-std=c11","-Wall","-Wextra","-Werror","-pedantic","-I",str(root/"main"),"-I",str(args.simulator.resolve()/"main"),str(root/"tests/test_drive_integration.c"),str(root/"main/telemetry.c"),"-lm","-o",str(exe)],check=True)
  subprocess.run([str(exe)],check=True)

with tempfile.TemporaryDirectory() as work:
 exe=pathlib.Path(work)/"test_dashboard"
 subprocess.run([os.environ.get("CC","cc"),"-std=c11","-Wall","-Wextra","-Werror","-I",str(root/"tests/stubs"),"-I",str(root/"main"),str(root/"tests/test_dashboard.c"),str(root/"main/telemetry.c"),str(root/"main/dash_source.c"),"-lm","-o",str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
