"""Build-time control laws; target code uses only fixed-point arithmetic."""
import math
from pathlib import Path

HERE=Path(__file__).resolve().parent

def q23(x):
    n=round(x*8388608)
    if not -8388608<=n<=8388608:raise ValueError(x)
    return min(n,8388607)

def pair(x,scale):
    n=round(x*scale)
    return [n&0xffffff,(n>>24)&0xffffff]

def rc(ms):
    alpha=-math.expm1(-1/(48*ms))
    mantissa,exponent=math.frexp(alpha)
    m=round(mantissa*8388608)
    if m==8388608:m//=2;exponent+=1
    return [m,-exponent]

def env(cutoff,amount):
    c=math.log(cutoff/313.8152786059267)/math.log(2394.411986817546/313.8152786059267)
    e=amount/100
    return ((1-c)*(3.773996325111173*e+.736965594166206)+
            c*(4.194548788411135*e+.864344900642434))/8, .048292930943553*c+.294391201442418

def generate():
    rows={
      'ach_env_corners':[q23(env(c,a)[0]) for c in (20,20000) for a in (0,100)],
      'ach_offset_ends':[q23(env(c,0)[1]) for c in (20,20000)],
      'ach_resonance':[q23(-math.expm1(-3*i/127)/-math.expm1(-3)) for i in range(128)],
      'ach_decay':[rc(30*100**(i/127)) for i in range(128)],
      'ach_initial_decay':[pair(math.exp(1/(48*30*100**(i/127))),2**40) for i in range(128)],
      'ach_slide':[rc(60+1020*i/127) for i in range(128)],
      'ach_fine':[pair(2**((-100+200*i/127)/1200)/2,2**47) for i in range(128)]
    }
    text='/* Generated control laws; regenerate with generate_controls.py. */\n'
    for name,values in rows.items():
        signed=name in ('ach_env_corners','ach_offset_ends')
        dimensions=f'[{len(values)}]'+('[2]' if isinstance(values[0],list) else '')
        body=','.join('{'+','.join(map(str,v))+'}' if isinstance(v,list) else str(v) for v in values)
        text+=f'static const {"int" if signed else "unsigned int"} {name}{dimensions}={{{body}}};\n'
    (HERE/'panel_constants.h').write_text(text,encoding='ascii')
    display='/* Display-only integer tables; no target pow/errno/CRT. */\n'
    for name,values in [
        ('cutoff',[round(20*1000**(i/256)) for i in range(257)]),
        ('decay',[round(30*100**(i/127)) for i in range(128)])]:
        display+=f'static const int ach_display_{name}[{len(values)}]={{'+','.join(map(str,values))+'};\n'
    (HERE/'panel_values.h').write_text(display,encoding='ascii')

if __name__=='__main__':generate()
