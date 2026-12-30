"""Optional Python QA harness: run the installed native compiler, not a Python frontend."""
import os
from pathlib import Path
import subprocess
import sys
import platform
ROOT=Path(__file__).resolve().parent
def compiler_command():
    override=os.environ.get('AEVRIX_COMPILER')
    if override:
        return [str(Path(override).resolve())]
    exe=ROOT/'bin'/('aevc.exe' if sys.platform=='win32' else 'aevc')
    inputs=[*ROOT.joinpath("native").glob("*.hpp"),*ROOT.joinpath("native").glob("*.cpp"),*ROOT.joinpath("runtime").glob("*.c"),ROOT/"runtime/av_runtime.h",ROOT/"install.sh",ROOT/"install.cmd"]
    machine={'amd64':'x86_64','aarch64':'arm64'}.get(platform.machine().lower(),platform.machine().lower())
    expected={'darwin':'macos','win32':'windows'}.get(sys.platform,sys.platform)+'-'+machine
    try:
        version=subprocess.run([str(exe),'--version'],capture_output=True,text=True,timeout=5)
        host=subprocess.run([str(exe),'--host'],capture_output=True,text=True,timeout=5)
        valid=version.returncode==0 and version.stdout.strip()=='1.0.0 (native C++ frontend; performance revision 2)' and host.returncode==0 and host.stdout.strip()==expected
    except (OSError,subprocess.TimeoutExpired): valid=False
    if not valid or any(x.stat().st_mtime>exe.stat().st_mtime for x in inputs):
        if sys.platform=='win32': subprocess.run(['cmd','/c',str(ROOT/'install.cmd')],cwd=ROOT,check=True)
        else: subprocess.run(['sh',str(ROOT/'install.sh')],cwd=ROOT,check=True)
    return [str(exe)]
