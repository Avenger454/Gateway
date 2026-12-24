"""Run from any directory. Requires a host C compiler, not ESP-IDF."""
import os,pathlib,subprocess,tempfile
root=pathlib.Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as work:
 exe=pathlib.Path(work)/"test_bench_counts"
 subprocess.run([os.environ.get("CC","cc"),"-std=c11","-Wall","-Wextra","-Werror","-I",str(root/"main"),str(root/"tests/test_bench_counts.c"),"-o",str(exe)],check=True)
 expected=" bench=1 unique=9 bad=2 duplicates=3 reordered=4 missing_to_high=3 next=12 out_of_range=5"
 if subprocess.check_output([str(exe)],text=True)!=expected:
  raise RuntimeError("benchmark snapshot output changed")
 print("PASS benchmark snapshot after live counters reset")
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


with tempfile.TemporaryDirectory() as work:
 exe=pathlib.Path(work)/"test_acquisition"
 subprocess.run([os.environ.get("CC","cc"),"-std=c11","-Wall","-Wextra","-Werror","-pedantic","-I",str(root/"main"),
                 str(root/"tests/test_acquisition.c"),str(root/"main/log_format.c"),
                 str(root/"main/imu_format.c"),str(root/"main/gps.c"),"-lm","-o",str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
import sys
subprocess.run([sys.executable,str(root/"tests/test_decode_log.py")],check=True)

with tempfile.TemporaryDirectory() as work:
 exe=pathlib.Path(work)/"test_log_writer"
 subprocess.run([os.environ.get("CC","cc"),"-std=c11","-Wall","-Wextra","-Werror","-I",str(root/"tests/stubs"),"-I",str(root/"main"),
                 str(root/"tests/test_log_writer.c"),str(root/"main/log_format.c"),"-lm","-o",str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
