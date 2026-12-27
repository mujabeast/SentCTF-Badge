"""Loopback-only preview of the approved Studio assets. No directory listing or file writes."""
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlsplit
import argparse
import webbrowser

from build import OUT, PAGES

ASSETS = set(PAGES) | {'badge.wasm', 'worker.js'}
TYPES = {
    '.html': 'text/html; charset=utf-8',
    '.css': 'text/css; charset=utf-8',
    '.js': 'text/javascript; charset=utf-8',
    '.txt': 'text/plain; charset=utf-8',
    '.webp': 'image/webp',
    '.woff2': 'font/woff2',
    '.svg': 'image/svg+xml',
    '.wasm': 'application/wasm',
}


class StudioPage(BaseHTTPRequestHandler):
    def log_message(self, *_):
        # Do not log a participant's browsing activity or query parameters.
        pass

    def do_HEAD(self):
        self.send_asset(False)

    def do_GET(self):
        self.send_asset(True)

    def send_asset(self, include_data):
        expected = '127.0.0.1:' + str(self.server.server_port)
        if self.headers.get('Host') != expected:
            self.send_error(HTTPStatus.FORBIDDEN)
            return
        name = urlsplit(self.path).path.removeprefix('/') or 'index.html'
        path = OUT / name
        if name not in ASSETS or path.is_symlink() or not path.is_file():
            self.send_error(HTTPStatus.NOT_FOUND)
            return
        body = path.read_bytes()
        self.send_response(HTTPStatus.OK)
        self.send_header('Content-Type', TYPES[path.suffix])
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-cache')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.send_header('X-Frame-Options', 'DENY')
        self.send_header('Permissions-Policy', 'serial=(self), microphone=(), camera=()')
        self.send_header('Referrer-Policy', 'no-referrer')
        self.end_headers()
        if include_data:
            try:
                self.wfile.write(body)
            except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
                pass


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', type=int, default=8871)
    parser.add_argument('--open', action='store_true')
    options = parser.parse_args()
    if not all((OUT / name).is_file() for name in ASSETS):
        raise SystemExit('Studio is not built. Follow the Studio README to generate the local assets.')
    try:
        host = ThreadingHTTPServer(('127.0.0.1', options.port), StudioPage)
    except OSError as error:
        if options.port != 8871:
            raise
        print('The default port is occupied. Serving on another loopback port.', flush=True)
        host = ThreadingHTTPServer(('127.0.0.1', 0), StudioPage)
    with host:
        url = f'http://127.0.0.1:{host.server_port}/'
        print(f'SentCTF Badge Studio: {url}\nKeep this window open. Press Ctrl+C to stop.', flush=True)
        if options.open:
            webbrowser.open(url)
        try:
            host.serve_forever()
        except KeyboardInterrupt:
            pass
