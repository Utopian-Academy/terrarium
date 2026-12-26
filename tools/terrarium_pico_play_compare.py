import os,subprocess,tempfile,sys,re
base,candidate,hook=map(os.path.abspath,sys.argv[1:4])
for biome in ['meadow','sky','ocean']:
 logs=[]
 for exe in [base,candidate]:
  with tempfile.TemporaryDirectory() as home:
   env=dict(os.environ,HOME=home,XDG_CONFIG_HOME=home,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',LD_PRELOAD=hook)
   r=subprocess.run([exe,'--biome',biome,'--seed','992','--scale','2','--tps','10'],env=env,text=True,capture_output=True,timeout=20)
   assert r.returncode==0,(biome,r.returncode,r.stderr)
   lines=[line for line in r.stderr.splitlines() if line.startswith(('PLAY_FRAME ','KEY ','TITLE ','PLAY_TEST '))]
   summary=re.search(r'PLAY_TEST frames=(\d+) controls=(\d+) read_failures=(\d+) quit=(\d+)',r.stderr)
   assert summary and int(summary[1])>8 and tuple(map(int,summary.groups()[1:]))==(6,0,1),(biome,r.stderr)
   logs.append(lines)
 assert logs[0]==logs[1],f'{biome}: deterministic real app frame/control trace changed\n'+ '\n'.join(logs[0])+'\n---\n'+'\n'.join(logs[1])
 print(biome,'PASS identical baseline/candidate actual rendered pixel hashes, virtual-time controls, title and quit trace')
 print('\n'.join(logs[1]))
