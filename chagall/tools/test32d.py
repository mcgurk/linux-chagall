#!/usr/bin/python3
import ctypes as c, os, sys
os.environ['EGL_PLATFORM']='surfaceless'
E,G=map(c.CDLL,['libEGL.so.1','libGLESv2.so.2'])
P,I,S,F=c.c_void_p,c.c_int,c.c_char_p,c.c_float
def fn(lib,name,ret,*args):
    f=getattr(lib,name)
    f.argtypes=args
    f.restype=ret
    return f
def egl(name,ret,*args):
    def checked(*a):
        r=fn(E,'egl'+name,ret,*args)(*a)
        if not r:
            raise SystemExit('%s failed: EGL %#x'%(name,E.eglGetError()))
        return r
    return checked
def attrs(*a): return (I*(len(a)+1))(*a,0x3038)
d=egl('GetDisplay',P,P)(None)
egl('Initialize',I,P,P,P)(d,None,None)
egl('BindAPI',I,I)(0x30a0)
cfg,n=P(),I()
egl('ChooseConfig',I,P,P,P,I,P)(d,attrs(0x3033,1,0x3040,4,0x3024,8,0x3023,8,0x3022,8),c.byref(cfg),1,c.byref(n))
if not n.value: raise SystemExit('No GLES2 RGB888 pbuffer')
surf=egl('CreatePbufferSurface',P,P,P,P)(d,cfg,attrs(0x3057,256,0x3056,256))
ctx=egl('CreateContext',P,P,P,P,P)(d,cfg,None,attrs(0x3098,2))
egl('MakeCurrent',I,P,P,P,P)(d,surf,surf,ctx)
renderer=fn(G,'glGetString',S,I)(0x1f01).decode()
print('Renderer:',renderer,flush=True)
mode=sys.argv[1:]
if mode not in (['clear'],['triangle']): raise SystemExit('Use clear or triangle')
if os.environ.get('LIBGL_ALWAYS_SOFTWARE')!='1' and 'panfrost' not in renderer.lower():
    raise SystemExit('Expected Panfrost')
triangle=mode==['triangle']
G.glViewport(0,0,256,256)
if triangle:
    p=G.glCreateProgram()
    def check(kind,obj,key):
        ok=I()
        getattr(G,'glGet'+kind+'iv')(obj,key,c.byref(ok))
        if not ok.value:
            buf=c.create_string_buffer(2048)
            getattr(G,'glGet'+kind+'InfoLog')(obj,len(buf),None,buf)
            raise SystemExit(buf.value)
    for typ,src in [(0x8b31,b'attribute vec2 pos; void main(){gl_Position=vec4(pos,0.,1.);}'),
                    (0x8b30,b'precision mediump float; void main(){gl_FragColor=vec4(1.,0.,0.,1.);}')]:
        sh=G.glCreateShader(typ)
        G.glShaderSource(sh,1,c.byref(S(src)),None)
        G.glCompileShader(sh)
        check('Shader',sh,0x8b81)
        G.glAttachShader(p,sh)
    G.glBindAttribLocation(p,0,b'pos')
    G.glLinkProgram(p)
    check('Program',p,0x8b82)
    G.glUseProgram(p)
    v=(F*6)(-.8,-.8,.8,-.8,0,.8)
    G.glVertexAttribPointer(0,2,0x1406,0,0,v)
    G.glEnableVertexAttribArray(0)
fn(G,'glClearColor',None,F,F,F,F)(0,0,1,1)
G.glClear(0x4000)
if triangle: G.glDrawArrays(4,0,3)
print('Test32D',mode[0],'before glFinish',flush=True)
G.glFinish()
failed=False
for x,y,target in [(128,128,(255,0,0) if triangle else (0,0,255)),(4,4,(0,0,255))]:
    b=(c.c_ubyte*4)()
    G.glReadPixels(x,y,1,1,0x1908,0x1401,b)
    err=G.glGetError()
    print(x,y,tuple(b[:3]),'GL error',hex(err))
    if err or tuple(b[:3])!=target: failed=True
E.eglTerminate.argtypes=[P]
E.eglTerminate(d)
if failed: raise SystemExit('TEST32D FAIL')
print('TEST32D PASS',renderer)
