#!/usr/bin/env python3
"""Offline account provisioning; secrets are never command-line arguments."""
import argparse, getpass, hashlib, os, re, secrets, tempfile
from pathlib import Path

def main():
    p=argparse.ArgumentParser()
    p.add_argument("username")
    p.add_argument("role", choices=("admin","manager","viewer"))
    p.add_argument("--file",default="data/accounts.txt")
    a=p.parse_args()
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,64}",a.username):
        p.error("Invalid username")
    password=getpass.getpass("Password (minimum 12 characters): ")
    if len(password)<12 or len(password.encode())>256:
        p.error("Invalid password length")
    if password!=getpass.getpass("Repeat password: "):
        p.error("Passwords differ")
    path=Path(a.file)
    path.parent.mkdir(parents=True,exist_ok=True)
    rows=path.read_text().splitlines() if path.exists() else []
    rows=[r for r in rows if not r.split() or r.split()[0]!=a.username]
    salt=secrets.token_bytes(16)
    digest=hashlib.pbkdf2_hmac("sha256",password.encode(),salt,600000)
    rows.append(f"{a.username} {a.role} {salt.hex()} {digest.hex()}")
    fd,tmp=tempfile.mkstemp(dir=path.parent,prefix=".accounts-")
    try:
        with os.fdopen(fd,"w") as out:
            out.write("\n".join(rows)+"\n")
        os.chmod(tmp,0o600)
        os.replace(tmp,path)
    finally:
        if os.path.exists(tmp):os.unlink(tmp)
    print("Account saved. Restart OpsFlow to load changes.")
if __name__=="__main__":main()
