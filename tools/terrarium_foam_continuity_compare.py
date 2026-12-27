"""Compare independently built actual shared renderer fixtures."""
import argparse, re, subprocess, os, tempfile
from pathlib import Path

ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('old');ap.add_argument('new');ap.add_argument('output')
a=ap.parse_args()
old,new=map(os.path.abspath,(a.old,a.new))
Path(a.output).mkdir(parents=True,exist_ok=True)

def run(exe,name,t,seed):
    with tempfile.TemporaryDirectory(prefix='terra-foam-') as home:
        p=subprocess.run([exe,str(t),str(seed)],env=dict(os.environ,HOME=home,XDG_CONFIG_HOME=home),capture_output=True,text=True,timeout=180)
        assert p.returncode==0,p.stderr
        Path(a.output,f'{seed}-{t}-{name}.log').write_text(p.stdout+p.stderr)
        rows={}
        for line in p.stdout.splitlines():
            if not line.startswith('depth='):continue
            fields=dict(re.findall(r'(\w+)=([^ ]+)',line))
            rows[int(fields['depth'])]=fields
        assert len(rows)==6,p.stdout
        return rows

for t,seed in ((2.,992),(2.,55),(4294967.296,992)):
    b,c=run(old,'old',t,seed),run(new,'new',t,seed)
    if t==2. and seed==992:assert max(int(b[d]['maxStep']) for d in (3,4))>=100
    print('seed',seed,'start',t,flush=True)
    for d in sorted(b):
        before,after=b[d],c[d]
        step=int(after['maxStep'])
        mean=abs(float(before['meanG'])-float(after['meanG']))
        peak=int(after['peakG'])
        assert step<=25,(d,before,after)
        assert mean<=0.50,(d,before,after)
        if d in (1,2):assert before['digest']==after['digest'],(d,before,after)
        if d in (3,4):assert peak>=int(before['peakG'])-10,(d,before,after)
        print(f' depth {d}: {before["maxStep"]}->{step}/255; mean green delta {mean:.4f}; peak green {before["peakG"]}->{peak}; samples {after["samples"]}; unaffected digest {"exact" if before["digest"]==after["digest"] else "changed as expected"}',flush=True)
print('PASS finite, bright, smooth shelf across seeds and 49.7-day visual phase; unconditionally breaking shallows exact.',flush=True)
