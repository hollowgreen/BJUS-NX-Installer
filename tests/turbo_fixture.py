# Local synthetic HTTPS server, with one deliberately slow file.
import http.server, ssl, sys, time, threading
from pathlib import Path
lock=threading.Lock()
active=peak=0
class Server(http.server.ThreadingHTTPServer):
    request_queue_size=32
    def handle_error(self,request,client_address): pass
class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version="HTTP/1.1"
    def log_message(self,*args): pass
    def do_GET(self):
        global active,peak
        data=b'x'*131072
        offset=0
        if (r:=self.headers.get('Range')):
            offset=int(r.split('=')[1].split('-')[0])
        with lock:
            active+=1;peak=max(peak,active)
        try:
            self.send_response(206 if offset else 200)
            self.send_header('Content-Length',str(len(data)-offset))
            if offset: self.send_header('Content-Range',f'bytes {offset}-{len(data)-1}/{len(data)}')
            self.end_headers()
            for pos in range(offset,len(data),16384):
                self.wfile.write(data[pos:pos+16384]);self.wfile.flush()
                if pos+16384<len(data): time.sleep(.18 if self.path=="/0" else .025)
        except (OSError,ssl.SSLError): pass
        finally:
            with lock:
                active-=1
                Path(sys.argv[3]).write_text(str(peak))
srv=Server(('127.0.0.1',0),Handler)
ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);ctx.load_cert_chain(sys.argv[1],sys.argv[2]);srv.socket=ctx.wrap_socket(srv.socket,server_side=True)
print(srv.server_address[1],flush=True)
srv.serve_forever()
