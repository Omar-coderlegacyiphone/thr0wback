# a pretend finger turns the wheel of a started iPod: finger.py <realpod> <folder from wheel.sh> <line it should find> (KEEP=1: with the way it learned)
import sys,os,struct,subprocess,time,math
rp,d,want=sys.argv[1:4]; W,H,WX,WY,R=640,960,320,640,170
for f in (('way.txt',) if not os.environ.get('KEEP') else ())+('pic','pipe','log.txt'):
    if os.path.exists(d+'/'+f): os.remove(d+'/'+f)
os.mkfifo(d+'/pipe'); p=subprocess.Popen([rp,'run',d,d+'/pic',d+'/pipe',d+'/log.txt'],stdout=subprocess.DEVNULL); time.sleep(float(os.environ.get("WAIT") or (6 if os.environ.get("KEEP") else 3))); q=os.open(d+'/pipe',os.O_RDWR)
def s(k,x,y): os.write(q,struct.pack('<IiffI',0x48435554,k,x,y,0))
def at(a): return (WX+R*math.sin(a))/W,(WY-R*math.cos(a))/H
def pic(): return open(d+'/pic','rb').read()[64:]
a=pic(); s(1,*at(.8))
for i in range(220): s(2,*at(.8+i*.05)); time.sleep(.02)
s(3,*at(.8)); time.sleep(.5); b=pic(); s(11,0x40,0); time.sleep(4.5); r=p.poll()
if r is None: p.kill()
t=open(d+'/log.txt').read(); n=sum(a[i]!=b[i] for i in range(0,len(a),4))
good=n>1000 and r==0 and ('is heard (line %s)'%want) in t and 'Home held' in t
print('finger, line %s:'%want,'ok' if good else 'BAD', n, 'dots changed'); 
if not good: print(r,t[:3000])
