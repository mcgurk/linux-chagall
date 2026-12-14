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
surf=egl('CreatePbufferSurface',P,P,P,P)(d,cfg,attrs(0x3057,512,0x3056,512))
ctx=egl('CreateContext',P,P,P,P,P)(d,cfg,None,attrs(0x3098,2))
egl('MakeCurrent',I,P,P,P,P)(d,surf,surf,ctx)
renderer=fn(G,'glGetString',S,I)(0x1f01).decode()
print('Renderer:',renderer,flush=True)

import time
offline=sys.argv[1:]==['--selftest']
if not offline and 'panfrost' not in renderer.lower():
    raise SystemExit('STOP: expected Panfrost')
p=G.glCreateProgram()
def check(kind,obj,key):
    ok=I()
    getattr(G,'glGet'+kind+'iv')(obj,key,c.byref(ok))
    if not ok.value:
        buf=c.create_string_buffer(2048)
        getattr(G,'glGet'+kind+'InfoLog')(obj,len(buf),None,buf)
        raise SystemExit(buf.value)
vert=b'attribute vec2 pos; void main(){gl_Position=vec4(pos,0.,1.);}'
frag=b"""
precision highp float;
uniform float angle;
float gear(vec2 q,float r,float a,float teeth){
    float d=length(q);
    float t=atan(q.y,q.x)+a;
    float edge=r+0.021*clamp(3.0*cos(teeth*t),-1.,1.);
    float ring=1.-smoothstep(edge-.005,edge+.005,d);
    float spokes=smoothstep(.72,.80,cos(6.*t));
    return ring*max(max(step(r*.73,d),spokes),1.-step(r*.31,d))*step(r*.16,d);
}
void main(){
    vec2 uv=gl_FragCoord.xy/256.-1.;
    vec3 col=vec3(.035,.075,.13)+.04*(1.-uv.y);
    col=mix(col,vec3(1.,.34,.14),gear(uv-vec2(-.35,.17),.54,angle,24.));
    col=mix(col,vec3(.13,.88,.78),gear(uv-vec2(.55,.17),.36,-1.5*angle+.13090,16.));
    col=mix(col,vec3(.99,.78,.22),gear(uv-vec2(-.35,-.64),.27,-2.*angle+.26180,12.));
    gl_FragColor=vec4(col.bgr,1.);
}
"""
for typ,src in [(0x8b31,vert),(0x8b30,frag)]:
    sh=G.glCreateShader(typ)
    G.glShaderSource(sh,1,c.byref(S(src)),None)
    G.glCompileShader(sh)
    check('Shader',sh,0x8b81)
    G.glAttachShader(p,sh)
G.glBindAttribLocation(p,0,b'pos')
G.glLinkProgram(p)
check('Program',p,0x8b82)
G.glUseProgram(p)
angle=G.glGetUniformLocation(p,b'angle')
uniform=fn(G,'glUniform1f',None,I,F)
v=(F*6)(-1,-1,3,-1,-1,3)
G.glVertexAttribPointer(0,2,0x1406,0,0,v)
G.glEnableVertexAttribArray(0)
G.glViewport(0,0,512,512)
buf=(c.c_ubyte*(512*512*4))()
if not offline:
    from Xlib import display,X,XK
    xd=display.Display()
    sc=xd.screen()
    if sc.root_depth!=24 or xd.display.info.image_byte_order!=X.LSBFirst:
        raise SystemExit('Expected depth 24, little endian')
    win=sc.root.create_window(100,100,512,512,0,24,X.InputOutput,X.CopyFromParent,
                              event_mask=X.KeyPressMask|X.StructureNotifyMask)
    win.set_wm_name('Chagall Test32H - '+renderer)
    close=xd.intern_atom('WM_DELETE_WINDOW')
    win.set_wm_protocols([close])
    gc=win.create_gc()
    win.map()
    xd.sync()
start=time.monotonic()
frames=0
while time.monotonic()-start<15:
    if not offline:
        while xd.pending_events():
            e=xd.next_event()
            if (e.type==X.DestroyNotify or (e.type==X.ClientMessage and e.data[1][0]==close)
                or (e.type==X.KeyPress and xd.keycode_to_keysym(e.detail,0)==XK.XK_Escape)):
                raise SystemExit
    t=time.monotonic()
    uniform(angle,frames*.2 if offline else (t-start)*.65)
    G.glDrawArrays(4,0,3)
    G.glReadPixels(0,0,512,512,0x1908,0x1401,buf)
    err=G.glGetError()
    if err: raise SystemExit('GL error '+hex(err))
    data=bytes(buf)
    if frames==0:
        if max(data[2::4])<220 or max(data[1::4])<180: raise SystemExit('Missing gear colors')
        print('Readback OK',flush=True)
        if offline: first=data
    if offline:
        if frames:
            if data==first: raise SystemExit('Static image')
            print('Selftest PASS')
            break
    else:
        for y in range(0,512,64):
            win.put_image(gc,0,y,512,64,X.ZPixmap,24,0,data[y*2048:(y+64)*2048])
        xd.sync()
    frames+=1
    time.sleep(max(0,1/30-(time.monotonic()-t)))
if not offline:
    print('TEST32H',frames,'frames, %.1f FPS including X11 copy'%(frames/(time.monotonic()-start)))
    xd.close()
E.eglTerminate.argtypes=[P]
E.eglTerminate(d)
