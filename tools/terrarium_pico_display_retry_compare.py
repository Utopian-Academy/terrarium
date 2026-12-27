"""Reproduce and gate failed lock/clear/copy on actual native Pico."""
import argparse, os, re, subprocess, tempfile
from pathlib import Path

ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('old');ap.add_argument('new');ap.add_argument('hook');ap.add_argument('output')
ap.add_argument('--nuance',action='store_true')
a=ap.parse_args()
old,new,hook=map(os.path.abspath,(a.old,a.new,a.hook))
Path(a.output).mkdir(parents=True,exist_ok=True)
for biome,full,voyage,clear in [('sky',False,False,False),('sky',True,False,True),('sky',True,True,False),('tropical',True,False,True)]:
    key=f'{biome}-{full}-{voyage}-{clear}'
    clean={}; faulty={}
    for exe,name in [(old,'old'),(new,'new')]:
        for inject in (False,True):
            with tempfile.TemporaryDirectory(prefix='terra-display-retry-') as home:
                Path(home,'.terrarium-panel').write_text('140 0 0\n')
                env=dict(os.environ,HOME=home,XDG_CONFIG_HOME=home,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',LD_PRELOAD=hook)
                if voyage:env['TEST_VOYAGE_GEOM']='1'
                if inject:
                    env['TEST_PRESENT_FAILURE']='1'
                    if clear:env.update(TEST_PRESENT_CLEAR='1',TEST_PRESENT_EXPOSE='1')
                cmd=[exe,'--biome',biome,'--seed','992','--scale','1','--circle','--panel','140','--tps','10']
                if full:cmd+=['--fullscreen']
                if voyage:cmd+=['--drift','1']
                if a.nuance:cmd+=['--detail','nuance']
                p=subprocess.run(cmd,env=env,capture_output=True,text=True,timeout=45)
                assert p.returncode==0 and 'stages=5 failures=0' in p.stderr,p.stderr
                Path(a.output,f'{key}-{name}-{inject}.log').write_text(p.stderr)
                rows=re.findall(r'^FRAME (\d+) (\S+) (\w+)$',p.stderr,re.M)
                if inject:
                    summary=re.search(r'FAULT_SUMMARY lock=(\d+) clear=(\d+) copy=(\d+) bad_present=(\d+)',p.stderr)
                    assert summary and tuple(map(int,summary.groups()))==(1,int(clear),1,(0 if name=='new' else 2+int(clear))),p.stderr
                    faulty[name]=rows
                else:clean[name]=rows
    assert clean['old']==clean['new'],key+' normal trace changed'
    assert [r[1:] for r in faulty['new']]==[r[1:] for r in clean['new']],key+' recovered visual trace changed'
    assert faulty['new'][-1][2]==faulty['new'][-2][2]==faulty['new'][-4][2],key+' frozen phase changed'
    print(key, 'PASS',len(clean['new']),'normal and recovered frames exact; failed uploads/clear/copy never presented; paused phase intact',flush=True)
