# installx, statusx, gox, goxd, erasex of a TEST ios3_boot: install.py <ios3_boot> <linuxbox> <its system> <work folder>
import sys,os,subprocess,shutil
tb,lb,sy,W=map(os.path.abspath,sys.argv[1:5]); shutil.rmtree(W,ignore_errors=True); os.makedirs(W)
open(W+'/gpuprobe','w').write('#!/bin/sh\n'); os.chmod(W+'/gpuprobe',0o755); bad=0
def run(c,yes='yes\n',**k):
    e=dict(os.environ,ASAN_OPTIONS='detect_leaks=0',TEST_LINUXBOX=lb,TEST_LINUXSYS=sy,TEST_VAR_MB='5000',THR0WBACK_UPDATED='1'); e.update(k)
    r=subprocess.run([tb,W,c],input=yes,capture_output=True,text=True,env=e,timeout=120); return r.returncode,r.stdout+r.stderr
def ok(n,c,o=''):
    global bad; bad+=not c; print('ok  ' if c else 'BAD ',n,'' if c else '\n'+o)
r,o=run('statusx'); ok('not in',r==0 and 'installed: no' in o and 'version: none' in o,o)
r,o=run('gox'); ok('no start without it',"NOT STARTED: Linux isn't installed" in o and r,o)
r,o=run('erasex'); ok('nothing to delete',r==0 and "Linux isn't on this phone" in o,o)
r,o=run('installx','no\n'); ok('no: nothing',not os.path.exists(W+'/linux'),o)
r,o=run('installx',TEST_VAR_MB='50'); ok('no room','needs 60 MB' in o and not os.path.exists(W+'/linux'),o)
r,o=run('installx',TEST_LINUXBOX='/nowhere'); ok('no program',"linuxbox isn't there" in o and r,o)
os.mkdir(W+'/linux'); open(W+'/linux/mine','w').write('x'); r,o=run('erasex'); ok('a folder that isn\'t ours stays',r==1 and os.path.exists(W+'/linux/mine') and "isn't our Linux" in o,o); os.unlink(W+'/linux/mine'); os.rmdir(W+'/linux')
r,o=run('installx',TEST_LINUXSYS=W); ok('no system: it fails',r==1 and 'FAILED: its disk' in o,o)
r,o=run('installx'); ok('installs',r==0 and 'INSTALLED: Linux' in o and '6 times 7 is 42' in o,o); print(o)
ok('its files',sorted(os.listdir(W+'/linux'))==['home.img','test.txt'],str(os.listdir(W+'/linux')))
open(W+'/linux/home.img','r+b').close(); a=os.path.getmtime(W+'/linux/home.img'); r,o=run('installx','no\n'); ok('again: only the test, the disk stays',r==0 and 'making its disk' not in o,o)
r,o=run('statusx'); ok('in',r==0 and 'installed: yes' in o and 'version: 6.8' in o,o)
r,o=run('gox','no\n'); ok('gox, no','Nothing done' in o,o)
r,o=run('gox',TEST_STOP='-1'); ok('gox, iOS 4 stays','NOT STARTED (log)' in o,o)
r,o=run('gox',TEST_STOP='0'); ok('gox starts','See you in Linux!' in o and 'REBOOT' in o and 'iPod' not in o,o); t=open(W+'/linux/boot.txt').read(); ok('its log','test: linuxbox run' in t and 'end: Linux' in t and 'iPod' not in t,t); print(t)
r,o=run('goxd','no\n'); ok('goxd, no','Nothing done' in o and 'goxd' in o,o)
r,o=run('goxd',TEST_STOP='0'); t=open(W+'/linux/boot.txt').read(); ok('goxd: with its desktop','See you in Linux!' in o and 'Linux 6.8 with its desktop' in t and 'linuxbox run desk,' in t,o+t)
shutil.copytree(sy,W+'/sy2',ignore=shutil.ignore_patterns('desktop.img')); r,o=run('goxd',TEST_LINUXSYS=W+'/sy2'); ok('goxd: no desktop there',"NOT STARTED: Linux's desktop isn't there" in o and r,o); r,o=run('gox','no\n',TEST_LINUXSYS=W+'/sy2'); ok('gox works without it','Nothing done' in o,o)
r,o=run('statusp'); ok('the iPod isn\'t in',r==0 and 'installed: no' in o,o)
r,o=run('erasex','no\n'); ok('erasex, no',os.path.exists(W+'/linux/home.img'),o)
r,o=run('erasex'); ok('erasex',r==0 and not os.path.exists(W+'/linux') and 'DELETED: Linux' in o,o)
print('install: %d bad'%bad); sys.exit(bool(bad))
