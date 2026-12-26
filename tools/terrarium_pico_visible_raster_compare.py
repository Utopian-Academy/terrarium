import os,subprocess,tempfile,resource,statistics,re,sys
base,candidate,hook=map(os.path.abspath,sys.argv[1:4])
def run(exe,biome,panel,circle,fullscreen=False):
 with tempfile.TemporaryDirectory() as home:
  env=dict(os.environ,HOME=home,XDG_CONFIG_HOME=home,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',LD_PRELOAD=hook)
  args=[exe,'--biome',biome,'--seed','992','--scale','1','--tps','10','--panel',str(panel)]
  if circle:args.append('--circle')
  if fullscreen:args+=['--fullscreen','--panel-x','3','--panel-y','5']
  b=resource.getrusage(resource.RUSAGE_CHILDREN)
  p=subprocess.run(args,env=env,text=True,capture_output=True,timeout=20)
  a=resource.getrusage(resource.RUSAGE_CHILDREN)
  assert p.returncode==0 and 'PLAY_TEST frames=21 controls=6 read_failures=0 quit=1' in p.stderr,(biome,p.returncode,p.stderr)
  trace=[line for line in p.stderr.splitlines() if line.startswith(('PLAY_FRAME ','KEY ','TITLE ','PLAY_TEST '))]
  return a.ru_utime+a.ru_stime-b.ru_utime-b.ru_stime,trace
for biome in ['meadow','sky','ocean']:
 for panel in [200,140]:
  samples={base:[],candidate:[]}
  for repeat in range(3):
   traces={}
   for exe in ([base,candidate] if repeat%2==0 else [candidate,base]):
    cpu,trace=run(exe,biome,panel,True)
    samples[exe].append(cpu);traces[exe]=trace
   assert traces[base]==traces[candidate],(biome,panel,'frame or control mismatch')
   print(biome,'circle',panel,repeat,'CPU base/candidate',round(samples[base][-1],4),round(samples[candidate][-1],4),'21 identical complete frame/control traces',flush=True)
  a,b=[statistics.median(samples[n]) for n in (base,candidate)]
  print(biome,'circle',panel,'PASS median CPU base/candidate',round(a,4),round(b,4),'reduction %',round(100*(a-b)/a,1),flush=True)
# Edge/rounding coverage: odd crop diameter, square crop and fullscreen offsets.
for panel,circle,fullscreen in [(139,True,False),(141,False,False),(140,True,True),(200,False,False)]:
 for biome in ['meadow','sky','ocean']:
  a,ta=run(base,biome,panel,circle,fullscreen)
  b,tb=run(candidate,biome,panel,circle,fullscreen)
  assert ta==tb,(biome,panel,circle,fullscreen,'frame or control mismatch')
  print(biome,'edge PASS',panel,'circle',circle,'fullscreen',fullscreen,'21 identical frames and control traces',flush=True)
