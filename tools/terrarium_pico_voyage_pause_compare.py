import os,subprocess,tempfile,sys,re
base,candidate,hook=map(os.path.abspath,sys.argv[1:4])
for mode in ['manual-step','no-step']:
 for name,exe in [('baseline',base),('candidate',candidate)]:
  with tempfile.TemporaryDirectory() as home:
   env=dict(os.environ,HOME=home,XDG_CONFIG_HOME=home,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',LD_PRELOAD=hook)
   if mode=='no-step':env['TERRARIUM_PAUSE_NO_STEP']='1'
   p=subprocess.run([exe,'--biome','sky','--seed','992','--scale','1','--circle','--panel','140','--tps','10','--drift','1'],env=env,capture_output=True,text=True,timeout=30)
   assert p.returncode==0 and 'VOYAGE_TEST' in p.stderr
   rows=re.findall(r'^TITLE (\d+) terrarium-pico \| (\w+) \|.*$',p.stderr,re.M)
   first=rows[0][1]
   switched=next((int(t),biome) for t,biome in rows if biome!=first)
   keys=[(int(t),int(k)) for t,k in re.findall(r'^KEY (\d+) (\d+)',p.stderr,re.M)]
   pause,resume=[t for t,k in keys if k==32];step=next((t for t,k in keys if k==46),None)
   assert switched[1]=='tropical'
   diffs={int(t):float(v) for t,v in re.findall(r'^VOYAGE_FRAME (\d+) \w+ meanRGB=([\d.]+)',p.stderr,re.M)}
   print(mode,name,'pause',pause,'step',step,'resume',resume,'destination',switched,'first-step RGB delta',diffs.get(step),'resume RGB delta',diffs[resume],flush=True)
   if name=='baseline':assert switched[0]<=resume, 'baseline defect expected but not observed'
   else:
    assert switched[0]>=resume+21000 and switched[0]<=resume+24000,'destination prematurely committed or failed to resume'
    if step is not None:
     assert re.search(r'^TITLE '+str(step)+r' terrarium-pico \| sky \|.*PAUSED$',p.stderr,re.M),'manual step changed to destination'
    assert diffs[step if step is not None else resume]<12.0,'visible jump at pause/step/resume'
   with open(mode+'-'+name+'-voyage.log','w') as f:f.write(p.stderr)
print('PASS voyage pause retains displayed phase, single-step and resume, destination completes after remaining active duration',flush=True)
