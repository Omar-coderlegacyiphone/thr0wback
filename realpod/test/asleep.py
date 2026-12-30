# it switches itself off; a finger switches it on again: asleep.py <realpod> <copy of wheel.sh's "sleeps" folder>
import sys,os,struct,subprocess,time
rp,d=sys.argv[1:3]
for f in ('way.txt','pic','pipe','log.txt'):
    if os.path.exists(d+'/'+f): os.remove(d+'/'+f)
os.mkfifo(d+'/pipe'); p=subprocess.Popen([rp,'run',d,d+'/pic',d+'/pipe',d+'/log.txt'],stdout=subprocess.DEVNULL); q=os.open(d+'/pipe',os.O_RDWR)
def s(k,x,y): os.write(q,struct.pack('<IiffI',0x48435554,k,x,y,0))
def pic(): return open(d+'/pic','rb').read()[64:]
def dots(b): return len(set(b[i:i+4] for i in range(0,len(b),4*97)))
time.sleep(3); a=pic(); time.sleep(6); off=pic(); s(1,.5,.5); time.sleep(.1); s(3,.5,.5); time.sleep(2.5); on=pic(); time.sleep(5)
s(11,0x40,0); time.sleep(4.5); r=p.poll()
if r is None: p.kill()
t=open(d+'/log.txt').read()
good=r==0 and a!=off and on!=off and 'it switched itself off' in t and 'a finger: on again' in t and t.rstrip() and 'Home held' in t
print('asleep:','ok' if good else 'BAD'); 
if not good: print(r,a!=off,on!=off,t[:2500])
