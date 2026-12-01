#!/usr/bin/env python3
"""Isolated exercise fixture. No real administrative privileges or device access."""
import argparse
import hmac
import ipaddress
import json
import os
import re
import time
from http.server import BaseHTTPRequestHandler, HTTPServer
from urllib.parse import urlsplit

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--bind",required=True,help="Specific RFC1918 lab interface IPv4")
args=parser.parse_args()
address=ipaddress.IPv4Address(args.bind)
if not any(address in ipaddress.ip_network(n) for n in ("10.0.0.0/8","172.16.0.0/12","192.168.0.0/16")):
    parser.error("Choose a private lab interface")
roles={"/sentinel/admin-test":"admin","/sentinel/device-test":"device"}
tokens={role:os.environ.get("PS_"+role.upper()+"_TOKEN","") for role in roles.values()}
if not all(re.fullmatch(r"[a-zA-Z0-9_-]{12,48}",t) for t in tokens.values()) or tokens["admin"]==tokens["device"]:
    parser.error("Set distinct disposable PS_ADMIN_TOKEN and PS_DEVICE_TOKEN")
class Handler(BaseHTTPRequestHandler):
    def log_message(self,*args):
        pass
    def do_GET(self):
        path=urlsplit(self.path).path
        role=roles.get(path)
        if role:
            presented=self.headers.get("X-Lab-Token","")
            ok=hmac.compare_digest(presented.encode(),tokens[role].encode())
            status=200 if ok else 403
        elif path in ("/sentinel/health","/sentinel/log-test","/sentinel/alert-test"):
            status=200
        else:
            status=404
        print(json.dumps({"time":time.time(),"source":self.client_address[0],"event":role or path,
                          "status":status}),flush=True)
        body=b"POCKETSENTINEL_OK" if status==200 else b"Denied"
        self.send_response(status)
        self.send_header("Content-Type","text/plain")
        self.send_header("Content-Length",str(len(body)))
        self.end_headers()
        self.wfile.write(body)
HTTPServer((str(address),8765),Handler).serve_forever()
