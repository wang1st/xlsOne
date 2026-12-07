"""All requests go to a loopback fake; no API key or model account is needed."""
import http.server, json, os, pathlib, subprocess, sys, tempfile, threading
requests = []
class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *_): pass
    def do_POST(self):
        raw = self.rfile.read(int(self.headers.get('Content-Length', '0')))
        assert self.headers.get('Authorization') == 'Bearer test-secret'
        assert b'never-upload' not in raw and b'test-secret' not in raw
        requests.append(self.path)
        if '/redirect/' in self.path:
            self.send_response(302); self.send_header('Location', 'http://127.0.0.1:1/leak'); self.end_headers(); return
        if '/limit/' in self.path:
            self.send_response(429); self.end_headers(); return
        if '/oversize/' in self.path:
            self.send_response(200); self.end_headers()
            try: self.wfile.write(b'x'*(4*1024*1024+1))
            except (BrokenPipeError, ConnectionResetError): pass
            return
        request = json.loads(raw)
        if 'messages' in request:
            context = json.loads(request['messages'][1]['content'])
            decisions = [dict(target_id=t['target_id'], status='suggested', operation='average', evidence_ids=[t['target_id']], reason='mock average') for t in context['targets']]
            response = {'choices':[{'finish_reason':'stop','message':{'content':json.dumps({'schema_version':1,'decisions':decisions})}}]}
        else: response = {'fixture': True}
        encoded=json.dumps(response).encode(); self.send_response(200); self.send_header('Content-Length',str(len(encoded))); self.end_headers(); self.wfile.write(encoded)
try: server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler)
except PermissionError:
    print('Loopback sockets denied by host sandbox; in-memory full-flow fixture covers this path separately')
    raise SystemExit(77)
thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
base=f'http://127.0.0.1:{server.server_port}'
try:
    subprocess.run([sys.argv[1],base+'/v1'],check=True,timeout=15)
    for suffix in ('redirect','limit','oversize'):
        subprocess.run([sys.argv[1],base+'/'+suffix,'expect-failure'],check=True,timeout=15)
    before=len(requests)
    with tempfile.TemporaryDirectory(prefix='xlsone-ai-mock-') as directory:
        env=dict(os.environ,XLSONE_AI_TEST_DIRECTORY=directory)
        subprocess.run([sys.argv[2],base+'/v1'],env=env,check=True,timeout=20)
        assert len(requests)-before==10, requests[before:]
        stored=pathlib.Path(directory,'ai-recipes.json').read_text()
        assert 'test-secret' not in stored and 'api_key' not in stored
    print('Loopback: auth, no redirects, limits, 100 files × 10 sheets = 10 requests; confirmed reuse = 0 requests')
finally: server.shutdown();server.server_close()
