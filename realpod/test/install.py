# installp, statusp, gop, erasep of a TEST ios3_boot, with a pretend Apple and a free test firmware: install.py <ios3_boot> <realpod> <firmware> <work folder>
import sys,os,io,zipfile,threading,subprocess,shutil,http.server
tb,rp,fw,W=map(os.path.abspath,sys.argv[1:5]); shutil.rmtree(W,ignore_errors=True); os.makedirs(W)
z=io.BytesIO(); q=zipfile.ZipFile(z,'w',zipfile.ZIP_DEFLATED); q.writestr('manifest.plist','x'); q.writestr('Firmware-4.3.1.1',open(fw,'rb').read()); q.close(); body=z.getvalue(); paths=[]
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(s):
        paths.append(s.path); a=int((s.headers.get('Range') or 'bytes=0-').split('=')[1].split('-')[0]); s.send_response(206); s.end_headers(); s.wfile.write(body[a:])
    def log_message(s,*a): pass
srv=http.server.HTTPServer(('127.0.0.1',0),H); threading.Thread(target=srv.serve_forever,daemon=True).start()
os.chmod(rp,0o755); open(W+'/gpuprobe','w').write('#!/bin/sh\n'); os.chmod(W+'/gpuprobe',0o755)
bad=0
def run(c,yes='yes\n',**k):
    e=dict(os.environ,ASAN_OPTIONS='detect_leaks=0',TEST_HOST='127.0.0.1',TEST_PORT=str(srv.server_port),TEST_POD_SIZE=str(len(body)),TEST_REALPOD=rp,TEST_VAR_MB='5000',THR0WBACK_UPDATED='1'); e.update(k)
    r=subprocess.run([tb,W,c],input=yes,capture_output=True,text=True,env=e,timeout=100); return r.returncode,r.stdout+r.stderr
def ok(n,c,o=''):
    global bad; bad+=not c; print('ok  ' if c else 'BAD ',n,'' if c else '\n'+o)
r,o=run('statusp'); ok('not in',r==0 and 'installed: no' in o,o)
r,o=run('gop'); ok('no start without it','NOT STARTED: the iPod isn' in o and r,o)
r,o=run('installp','no\n'); ok('no: nothing',not os.path.exists(W+'/ipod') and not paths,o)
r,o=run('installp',TEST_VAR_MB='100'); ok('no room','needs 160 MB' in o,o)
r,o=run('installp'); ok('installs',r==0 and 'INSTALLED:' in o and paths==['/iPod/SBML/osx/bundles/061-2691.20060912.ipDcw/iPod_4.3.1.1.ipsw'],o); print(o)
ok('its files',sorted(os.listdir(W+'/ipod'))==['disk.img','software.bin','test.txt','trace.txt','way.txt'],str(os.listdir(W+'/ipod')) if os.path.isdir(W+'/ipod') else '')
t=open(W+'/ipod/test.txt').read(); ok('its test is kept','million steps' in t and 'switched on' in t,t)
r,o=run('statusp'); ok('in',r==0 and 'installed: yes' in o and 'version: 3.1.1' in o,o)
r,o=run('gop','no\n'); ok('gop, no','Nothing done' in o,o)
r,o=run('gop',TEST_STOP='-1'); ok('gop, iOS 4 stays','NOT STARTED (log)' in o,o)
r,o=run('gop',TEST_STOP='0'); ok('gop starts','See you in the iPod!' in o and 'REBOOT' in o,o); t=open(W+'/ipod/boot.txt').read(); ok('its log','test: realpod run' in t and 'end: the iPod' in t,t)
r,o=run('erasep','no\n'); ok('erase, no',os.path.exists(W+'/ipod/disk.img'),o)
r,o=run('erasep'); ok('erases',not os.path.exists(W+'/ipod') and 'DELETED' in o,o)
print('install:','BAD' if bad else 'all ok')
