import os,re,subprocess,sys,tempfile
old,new,hook=map(os.path.abspath,sys.argv[1:4])
for biome in ('sky','ocean','meadow'):
 for full in (False,True):
  traces={}
  for name,exe in [('baseline',old),('candidate',new)]:
   with tempfile.TemporaryDirectory() as home:
    open(home+'/.terrarium-panel','w').write('140 0 0\n')
    env=dict(os.environ,HOME=home,XDG_CONFIG_HOME=home,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',LD_PRELOAD=hook)
    args=[exe,'--biome',biome,'--seed','992','--scale','1','--circle','--panel','140','--tps','10']
    if full:args.append('--fullscreen')
    p=subprocess.run(args,env=env,text=True,capture_output=True,timeout=30)
    assert p.returncode==0 and 'stages=5 failures=0' in p.stderr
    rows=re.findall(r'^FRAME (\d+) (\S+) (\w+)$',p.stderr,re.M)
    traces[name]=rows
    assert 'PAUSE 300' in p.stderr and 'EDIT 1100' in p.stderr and 'EDIT 2700' in p.stderr and 'EXPOSE 4300' in p.stderr
    if name=='baseline':assert len(rows)==2 and 'panel 128' not in p.stderr
    else:
     assert len(rows)==5 and 'panel 128 | PAUSED' in p.stderr
     assert rows[2][2]!=rows[1][2]
     assert rows[3][2]==rows[4][2]==rows[1][2]
     assert all('tick 1' in line for line in p.stderr.splitlines() if line.startswith('TITLE ') and 'PAUSED' in line)
    with open(f'{biome}-{full}-{name}.log','w') as f:f.write(p.stderr)
  assert traces['baseline']==traces['candidate'][:2]
  print(biome, 'fullscreen' if full else 'windowed','PASS exact prior/restore/expose hash',traces['candidate'][1][2],flush=True)
print('PASS all six geometry controls, 12 original frames preserved, 12 restoration/expose frames exact, no ticks during pause',flush=True)
# Also exercise a paused, mid-flight automatic voyage.
traces={}
for name,exe in [('baseline',old),('candidate',new)]:
 with tempfile.TemporaryDirectory() as home:
  open(home+'/.terrarium-panel','w').write('140 0 0\n')
  env=dict(os.environ,HOME=home,XDG_CONFIG_HOME=home,SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software',TEST_VOYAGE_GEOM='1',LD_PRELOAD=hook)
  p=subprocess.run([exe,'--biome','sky','--seed','992','--scale','1','--circle','--panel','140','--tps','10','--fullscreen','--drift','1'],env=env,text=True,capture_output=True,timeout=30)
  assert p.returncode==0 and 'stages=5 failures=0' in p.stderr and 'PAUSE 67500' in p.stderr
  assert 'tropical' not in p.stderr
  traces[name]=re.findall(r'^FRAME (\d+) (\S+) (\w+)$',p.stderr,re.M)
  with open(f'voyage-{name}.log','w') as f:f.write(p.stderr)
a,b=traces['baseline'],traces['candidate']
assert len(a)==45 and a==b[:len(a)] and len(b)==len(a)+3
assert b[-3][2]!=a[-1][2] and b[-2][2]==b[-1][2]==a[-1][2]
print('PASS paused in-flight voyage geometry, 45 original frames identical; 2 restore/expose exact; no premature destination',flush=True)
