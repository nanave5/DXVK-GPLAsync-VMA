#!/usr/bin/env python3
"""Smoke-test a worker executable on its actual runtime (Linux or Wine)."""
import random, struct, subprocess, sys
rng=random.Random(5)
requests=[]; expected=[]
for count in (1, 32, 4096):
    h=struct.pack('<4sI',b'DXH1',count); data=bytearray(h); reply=bytearray(h)
    for i in range(count):
        a=bytes(rng.randrange(256) for _ in range(16)); b=bytearray(a)
        if i%2: b[i%16]^=1
        data+=a+b; reply.append(a==b)
    requests.append(data); expected.append(reply)
cmd=sys.argv[1:]
if not cmd: raise SystemExit('test.py COMMAND [ARG ...]')
r=subprocess.run(cmd,input=b''.join(requests),stdout=subprocess.PIPE,check=True,timeout=30)
assert r.stdout==b''.join(expected), 'Mismatch'
for bad in (b'BAD!'+struct.pack('<I',1),struct.pack('<4sI',b'DXH1',4097),struct.pack('<4sI',b'DXH1',1)+b'\0'):
    r=subprocess.run(cmd,input=bad,stdout=subprocess.PIPE,timeout=30)
    assert r.returncode!=0 and not r.stdout
print('PASS: 4129 comparisons, 3 malformed-request tests')
