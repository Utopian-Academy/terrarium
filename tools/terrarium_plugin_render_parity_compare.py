"""Compare actual DPF exporter render parity fixture across exact trees."""
import argparse, os, re, subprocess, tempfile
from pathlib import Path

ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('baseline');ap.add_argument('main_only');ap.add_argument('optional');ap.add_argument('output')
a=ap.parse_args()
Path(a.output).mkdir(parents=True,exist_ok=True)
logs={}
for name,path in [('baseline',a.baseline),('main-only',a.main_only),('optional',a.optional)]:
    with tempfile.TemporaryDirectory(prefix='terra-exporter-parity-') as home:
        p=subprocess.run([os.path.abspath(path)],env=dict(os.environ,HOME=home,XDG_CONFIG_HOME=home),capture_output=True,text=True,timeout=240)
        assert p.returncode==0 and 'PASS actual DPF exporter' in p.stdout,p.stdout+p.stderr
        Path(a.output,f'{name}-plugin-render.log').write_text(p.stdout+p.stderr)
        frames=re.findall(r'^FRAME (\d+) (\d+) (\d+) ([0-9a-f]+)$',p.stdout,re.M)
        dsp=re.findall(r'^DSP .*$',p.stdout,re.M)
        assert len(dsp)==9 and len(frames)>=9*25,p.stdout
        logs[name]=frames,dsp
base,main,opt=(logs[n] for n in ('baseline','main-only','optional'))
assert base[1]==main[1]==opt[1], 'MIDI or host parameters changed'
assert main==opt, 'Optional Pico detail affected actual default plugin frame or DSP'
assert [r[:3] for r in base[0]]==[r[:3] for r in main[0]],'world tick/biome/weather changed'
for b in range(9):
    rows=[(x,y) for x,y in zip(base[0],main[0]) if int(x[0])==b]
    changed=sum(x[3]!=y[3] for x,y in rows)
    if b==8:assert changed==0,'sky must be ordinary unchanged'
    print(f'biome {b}: {len(rows)} actual editor frames, {changed} intended visual changes; main-only/optional exact',flush=True)
print(f'PASS actual DPF exporter {len(base[0])} frames, {len(base[1])} MIDI/parameter traces equal across all trees; default plugin does not use Pico Nuance',flush=True)
