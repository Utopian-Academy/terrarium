"""Linux CMake Makefiles static exporter test, same common DSP objects.
Rebuild the actual plugin translation unit with a supplied shared renderer
header include root, then relink the *same* static exporter harness.
No dynamic plugin installation/source edits; no alternate ABI implementation.
"""
import argparse,json,os,shlex,subprocess
from pathlib import Path
ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('build');ap.add_argument('include');ap.add_argument('output')
a=ap.parse_args()
build,inc,out=map(lambda p:Path(p).resolve(),(a.build,a.include,a.output))
assert (inc/'terrarium_pixelview.hpp').is_file()
out.mkdir(parents=True,exist_ok=True)
commands=json.loads((build/'compile_commands.json').read_text())
cmd=next(x for x in commands if x['file'].endswith('/plugin/TerrariumPlugin.cpp'))
args=shlex.split(cmd['command'])
args.insert(1,'-I'+str(inc))
args[args.index('-o')+1]=str(out/'TerrariumPlugin.cpp.o')
print(shlex.join(args),flush=True)
subprocess.run(args,cwd=cmd['directory'],check=True)
dsp=build/'CMakeFiles/terrarium-vat-dsp.dir/src'
archive=out/'libterrarium-vat-dsp.a'
subprocess.run(['ar','rcs',str(archive),str(out/'TerrariumPlugin.cpp.o')]+[str(dsp/f'terrarium_{name}.cpp.o') for name in ('core','audio','patch')],check=True)
link=shlex.split((build/'CMakeFiles/terrarium-plugin-render-parity-check.dir/link.txt').read_text())
link=[x for x in link if not x.startswith('-Wl,--dependency-file=')]
link[link.index('-o')+1]=str(out/'terrarium-plugin-render-parity-check')
link[link.index('libterrarium-vat-dsp.a')]=str(archive)
print(shlex.join(link),flush=True)
subprocess.run(link,cwd=build,check=True)
