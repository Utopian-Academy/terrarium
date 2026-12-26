import os,subprocess,tempfile,resource,statistics,re,sys
base,candidate,hook=map(os.path.abspath,sys.argv[1:4])
for panel in [200,140]:
 data={base:[],candidate:[]}
 for repeat in range(3):
  traces={}
  for exe in ([base,candidate] if repeat%2==0 else [candidate,base]):
   with tempfile.TemporaryDirectory() as home:
    env=dict(os.environ,HOME=home,XDG_CONFIG_HOME=home,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',LD_PRELOAD=hook,TERRARIUM_TEST_RENDER_ONLY='1')
    b=resource.getrusage(resource.RUSAGE_CHILDREN)
    p=subprocess.run([exe,'--biome','sky','--seed','992','--scale','1','--tps','1','--circle','--panel',str(panel)],env=env,text=True,capture_output=True,timeout=30)
    a=resource.getrusage(resource.RUSAGE_CHILDREN)
    assert p.returncode==0 and 'controls=1 read_failures=0 quit=1' in p.stderr
    dt=a.ru_utime+a.ru_stime-b.ru_utime-b.ru_stime;data[exe].append(dt);traces[exe]=p.stderr
   assert 'PLAY_TEST' in traces[exe]
  assert traces[base]==traces[candidate],'steady sky visual trace changed'
  print('steady sky',panel,'run',repeat,'CPU',round(data[base][-1],4),round(data[candidate][-1],4),re.findall(r'PLAY_TEST frames=(\d+)',traces[base]),'exact trace',flush=True)
 a,b=[statistics.median(data[n]) for n in (base,candidate)]
 print('steady sky',panel,'median CPU',round(a,4),round(b,4),'reduction %',round(100*(a-b)/a,1),flush=True)
