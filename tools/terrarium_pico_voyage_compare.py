import os,subprocess,tempfile,sys,re
base,candidate,hook=map(os.path.abspath,sys.argv[1:4])
for panel,circle,fullscreen in [(140,True,False),(141,False,False),(140,True,True)]:
 logs=[]
 for exe in [base,candidate]:
  with tempfile.TemporaryDirectory() as home:
   env=dict(os.environ,HOME=home,XDG_CONFIG_HOME=home,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',LD_PRELOAD=hook,TERRARIUM_TEST_VOYAGE='1')
   args=[exe,'--biome','sky','--seed','992','--scale','1','--tps','10','--panel',str(panel),'--drift','1']
   if circle:args.append('--circle')
   if fullscreen:args+=['--fullscreen','--panel-x','3','--panel-y','5']
   r=subprocess.run(args,env=env,text=True,capture_output=True,timeout=30)
   assert r.returncode==0,(r.returncode,r.stderr)
   lines=[line for line in r.stderr.splitlines() if line.startswith(('PLAY_FRAME ','TITLE ','PLAY_TEST '))]
   biomes=re.findall(r'^TITLE terrarium-pico \| (\w+) \|',r.stderr,re.M)
   summary=re.search(r'PLAY_TEST frames=(\d+) controls=(\d+) read_failures=(\d+) quit=(\d+)',r.stderr)
   assert summary and int(summary[1])>55 and tuple(map(int,summary.groups()[1:]))==(1,0,1) and biomes[-1]!=biomes[0],(r.stderr)
   logs.append(lines)
 assert logs[0]==logs[1],f'voyage mismatch panel {panel}, circle={circle}, fullscreen={fullscreen}'
 print('VOYAGE PASS',panel,circle,fullscreen,len([l for l in logs[1] if l.startswith('PLAY_FRAME')]),'exact frame hashes, including start/complete of crossing',flush=True)
 print(logs[1][-1])
