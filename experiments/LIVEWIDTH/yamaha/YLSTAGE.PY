"""Stage exact-profile Win3 lock helpers copied/qualified for the Yamaha labs."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
def put(p,s):p.write_bytes(s.replace("\n","\r\n").encode("latin1"))
def one(s,a,b):
    if s.count(a)!=1:raise ValueError((a,s.count(a)))
    return s.replace(a,b)
def witness(out,name):
    base=(HERE/"YLSTOCK.H").read_text()
    dc=(HERE/"YLDC.H").read_text()
    put(out,base+"\n"+dc+"\n"+(HERE/name).read_text())
