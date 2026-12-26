import os,subprocess,tempfile,time,resource,sys,re,statistics
base,candidate,hook=map(os.path.abspath,sys.argv[1:4])
for mode in ('windowed','fullscreen'):
 records={}
 for name,exe in [('baseline',base),('candidate',candidate)]:
  for run in range(2):
   with tempfile.TemporaryDirectory() as home:
    open(home+'/.terrarium-panel','w').write('140 0 0\n')
    env=dict(os.environ,HOME=home,XDG_CONFIG_HOME=home,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',LD_PRELOAD=hook)
    b=resource.getrusage(resource.RUSAGE_CHILDREN);start=time.monotonic()
    args=[exe,'--calibrate','--scale','2','--seed','992','--tps','60']
    if mode=='fullscreen':args.append('--fullscreen')
    r=subprocess.run(args,env=env,text=True,capture_output=True,timeout=10)
    a=resource.getrusage(resource.RUSAGE_CHILDREN);elapsed=time.monotonic()-start;cpu=a.ru_utime+a.ru_stime-b.ru_utime-b.ru_stime
    print(mode,name,run, f'wall={elapsed:.3f}s cpu={cpu:.3f}s',flush=True)
    print(r.stderr.strip(),flush=True)
    m=re.search(r'CAL_TEST frames=(\d+) changes=(\d+) locks=(\d+) read_failures=(\d+) initial=(\d+) changed=(\d+) file=(\d+) quit=(\d+)',r.stderr)
    assert r.returncode==0 and m, 'actual probe exit/summary'
    frames,changes,locks,fail,initial,changed,wrote,quit=map(int,m.groups())
    assert (changes,fail,initial,changed,wrote,quit)==(2,0,1,1,1,1),'calibration input/output/quit'
    hashes=re.findall(r'^FRAME (.+)$',r.stderr,re.M);assert len(hashes)==2
    if name=='candidate':assert frames<=4 and locks<=4, 'candidate failed static-idle bound'
    records.setdefault(name,[]).append((cpu,hashes,frames))
 assert all(a[1]==records['baseline'][0][1] for v in records.values() for a in v),'exact full framebuffer hashes changed'
 print(mode,'PASS exact full-frame initial/edited hashes, live file and graceful stop; mean CPU',*[round(statistics.mean(a[0] for a in records[n]),3) for n in ['baseline','candidate']],flush=True)
