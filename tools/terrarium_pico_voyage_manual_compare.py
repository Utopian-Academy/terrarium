"""Linux: exercise actual Pico event loop while automatic voyage is active."""
import os, re, subprocess, sys, tempfile
base, candidate, hook = map(os.path.abspath, sys.argv[1:4])
for mode in ['biome-key','reseed-key','biome-signal','reseed-signal']:
    traces=[]
    for name, exe in [('baseline',base),('candidate',candidate)]:
        with tempfile.TemporaryDirectory() as home:
            env = dict(os.environ, HOME=home, XDG_CONFIG_HOME=home,
                       SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',LD_PRELOAD=hook)
            if mode.startswith('reseed'): env['TEST_RESEED']='1'
            if mode.endswith('signal'): env['TEST_REMOTE']='1'
            p = subprocess.run([exe,'--biome','sky','--seed','992','--scale','1',
                                '--circle','--panel','140','--tps','10','--drift','1'],
                               env=env, text=True,capture_output=True,timeout=30)
            assert p.returncode==0 and 'VOYAGE_TEST frames=80 controls=2 read_failures=0 quit=1' in p.stderr
            rows=[(int(t),b,int(n)) for t,b,n in re.findall(r'^TITLE (\d+) terrarium-pico \| (\w+) \| tick (\d+)',p.stderr,re.M)]
            manual=int(re.search(r'^MANUAL (\d+)',p.stderr,re.M)[1])
            traces.append([line for line in p.stderr.splitlines() if line.startswith("VOYAGE_FRAME ") and int(line.split()[1])<manual])
            expected='sky' if mode.startswith('reseed') else 'meadow'
            selected=next((t,b,n) for t,b,n in rows if t>=manual and b==expected and n<=1)
            following=[(t,b,n) for t,b,n in rows if t>=selected[0]]
            bad=next(((t,b,n) for t,b,n in following if b!=expected),None)
            print(mode,name,'manual',manual,'selected',selected,'stale destination',bad,'final',rows[-1],flush=True)
            if name=='baseline': assert bad is not None and bad[1]=='tropical'
            else: assert bad is None and rows[-1][2]>30
            with open(mode+'-'+name+'.log','w') as f:f.write(p.stderr)
    assert traces[0]==traces[1], 'pre-selection pixels changed'
# Verify cancellation restarts (rather than disables) automatic travel.
with tempfile.TemporaryDirectory() as home:
    env=dict(os.environ,HOME=home,XDG_CONFIG_HOME=home,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',LD_PRELOAD=hook,TEST_LONG='1')
    p=subprocess.run([candidate,'--biome','sky','--seed','992','--scale','1','--circle','--panel','140','--tps','10','--drift','1'],env=env,text=True,capture_output=True,timeout=30)
    assert p.returncode==0 and 'read_failures=0 quit=1' in p.stderr
    rows=[(int(t),b) for t,b in re.findall(r'^TITLE (\d+) terrarium-pico \| (\w+) \|',p.stderr,re.M)]
    next_stop=next((t,b) for t,b in rows if t>67500 and b!='meadow')
    assert 155500<=next_stop[0]<=158500,next_stop
    print('rescheduled voyage completes',next_stop,flush=True)
    with open('rescheduled-candidate.log','w') as f:f.write(p.stderr)
print('PASS all four direct/remote world selections persist; no stale destination before replacement voyage interval',flush=True)
