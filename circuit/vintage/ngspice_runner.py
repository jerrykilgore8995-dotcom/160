"""Thin libngspice shared-library execution interface; no external executable needed."""
import ctypes as C
from pathlib import Path
import numpy as np
class Complex(C.Structure):_fields_=[("cx_real",C.c_double),("cx_imag",C.c_double)]
class Vector(C.Structure):
    _fields_=[("v_name",C.c_char_p),("v_type",C.c_int),("v_flags",C.c_short),("v_realdata",C.POINTER(C.c_double)),("v_compdata",C.POINTER(Complex)),("v_length",C.c_int)]
CB=C.CFUNCTYPE(C.c_int,C.c_char_p,C.c_int,C.c_void_p)
EXIT=C.CFUNCTYPE(C.c_int,C.c_int,C.c_bool,C.c_bool,C.c_int,C.c_void_p)
class Spice:
    def __init__(self):
        self.lib=C.CDLL('libngspice.so.0')
        self.log=[]
        self.out=CB(lambda x,i,u:self.log.append(x.decode(errors='replace')) or 0)
        self.status=CB(lambda x,i,u:0)
        self.exit=EXIT(lambda a,b,c,d,e:0)
        self.lib.ngSpice_Init.argtypes=[CB,CB,EXIT,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p]
        self.lib.ngSpice_Init(self.out,self.status,self.exit,None,None,None,None)
        self.lib.ngSpice_Command.argtypes=[C.c_char_p]
        self.lib.ngSpice_Command.restype=C.c_int
        self.lib.ngGet_Vec_Info.argtypes=[C.c_char_p]
        self.lib.ngGet_Vec_Info.restype=C.POINTER(Vector)
        self.cmd("set nomoremode")
    def cmd(self,s):
        return self.lib.ngSpice_Command(s.encode())
    def source(self,path):
        self.cmd("destroy all")
        self.log.clear()
        self.cmd("source "+str(Path(path).resolve()))
    def vec(self,name):
        q=self.lib.ngGet_Vec_Info(name.encode())
        if not q: raise ValueError("No vector "+name+"\n"+"\n".join(self.log[-15:]))
        v=q.contents
        if v.v_realdata:return np.ctypeslib.as_array(v.v_realdata,shape=(v.v_length,)).copy()
        if v.v_compdata:return np.array([v.v_compdata[i].cx_real+1j*v.v_compdata[i].cx_imag for i in range(v.v_length)])
        raise ValueError(name)
    def run(self,path,analysis,vectors):
        self.source(path);self.cmd(analysis)
        return {v:self.vec(v) for v in vectors}
if __name__=='__main__':
    import os
    p=Path(__file__).resolve().parents[1]/"spice"
    os.chdir(p);s=Spice()
    s.source(p/"full_audio_600_bench.cir");s.cmd("op")
    print(s.log[-20:]);print("collector",s.vec("v(col)"))
