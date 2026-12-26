"""Actual Linux SDL desktop rendered-frame cache lifetime regression."""
import os,re,subprocess,sys,tempfile
old,new,hook=map(os.path.abspath,sys.argv[1:4])
traces={}
for mode in ('ripple','clean'):
  for name,exe in [('baseline',old),('candidate',new)]:
    with tempfile.TemporaryDirectory() as home:
      env=dict(os.environ,HOME=home,XDG_CONFIG_HOME=home,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',LD_PRELOAD=hook)
      if mode=='clean':env['TEST_CLEAN']='1'
      p=subprocess.run([exe,'--windowed','--biome','meadow','--patch',home+'/probe.patch','--daynight','off'],env=env,capture_output=True,text=True,timeout=30)
      assert p.returncode==0 and 'DESKTOP_TEST frames=39 controls=4 read_failures=0' in p.stderr
      assert len(re.findall(r'^TITLE .*?tick 0 \| PAUSED',p.stderr,re.M))==39
      rows=[(int(t),h,int(n)) for t,h,n in re.findall(r'^DESKTOP_FRAME (\d+) (\w+) changed=(\d+)',p.stderr,re.M)]
      assert len(rows)==39 and rows[0][2]==0
      traces[mode,name]=rows
      print(mode,name,'initial',rows[0],'last active',rows[30],'first expiry',rows[31],'final',rows[-1],flush=True)
      with open(mode+'-'+name+'-desktop.log','w') as f:f.write(p.stderr)
base,cand=traces['ripple','baseline'],traces['ripple','candidate']
assert base[:31]==cand[:31], 'active ripple visuals changed'
assert base[30][2]>0 and all(row[1:]==base[30][1:] for row in base[31:]), 'baseline frozen ripple not reproduced'
assert all(row[1:]==cand[0][1:] for row in cand[31:]), 'expired ripple not removed'
assert traces['clean','baseline']==traces['clean','candidate']
assert all(row[1:]==cand[0][1:] for row in traces['clean','candidate'])
print('PASS 31 active/initial frames + 39 no-click frames exact; all eight post-expiry frames restored',flush=True)

# Desktop uses tick-driven biome morph, not a second pending world. Check the
# existing transition/reseed/paused lifecycle quantitatively, unchanged here.
logs=[]
for name,exe in [('baseline',old),('candidate',new)]:
  with tempfile.TemporaryDirectory() as home:
    env=dict(os.environ,HOME=home,XDG_CONFIG_HOME=home,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',LD_PRELOAD=hook,TEST_MORPH='1')
    p=subprocess.run([exe,'--windowed','--biome','meadow','--patch',home+'/probe.patch','--daynight','off'],env=env,text=True,capture_output=True,timeout=30)
    assert p.returncode==0 and 'DESKTOP_TEST frames=39 controls=7 read_failures=0' in p.stderr
    rows=[(int(t),b,int(n)) for t,b,n in re.findall(r'^TITLE (\d+) .*?biome (\w+) \| 200x112 \| tick (\d+)',p.stderr,re.M)]
    assert rows[0][1]=='meadow' and all(b=='wetland' for t,b,n in rows if t>=100)
    assert any(t==1800 and n<=1 for t,b,n in rows)
    logs.append([line for line in p.stderr.splitlines() if line.startswith(('DESKTOP_FRAME ','TITLE ','DESKTOP_TEST '))])
    with open('morph-'+name+'-desktop.log','w') as f:f.write(p.stderr)
assert logs[0]==logs[1], 'desktop morph/reseed/pause trace changed'
print('PASS 39 actual desktop biome/reseed/pause frame and title hashes exact; no stale destination',flush=True)
