#pragma once
#include "eglimage.h"
#include "animation.h"
namespace hw {
// Called only by the direct afterRendering connection. Repaint the last
// texture even between decoder callbacks since Qt clears its framebuffer.
static Counter animate,willAt,redraw,blockTouch;
static Rect where;                                       // of the picture, from the lower left corner
static Counter broken,tile,across;                       // across: how much of the width is shown (shared.h)
static U paint(bool show) {
    static Animation animation;
    static U program, packedProgram, tex[2][2], width, height;
    static bool allocated[2],cached;
    redraw.put(0);
    bool playing=motion.active.get() && motion.takes.get() && !broken.get();
    if(!playing) blockTouch.put(0);
    if(!program && (!playing || !motion.ready.get())) return 0;
    static HANDLE lib=LoadLibraryW(L"libGLESv2.dll");
    if(!lib) return 120;
#define SP_WIDE(s) L##s
#define SP_GL(n,r,...) static auto n=(r(*)(__VA_ARGS__))GetProcAddressW(lib,L"gl" SP_WIDE(#n)); if(!n) return 121
    SP_GL(CreateProgram,U);
    SP_GL(DeleteProgram,void,U);
    SP_GL(CreateShader,U,U);
    SP_GL(ShaderSource,void,U,int,const char**,const int*);
    SP_GL(CompileShader,void,U);
    SP_GL(AttachShader,void,U,U);
    SP_GL(DeleteShader,void,U);
    SP_GL(BindAttribLocation,void,U,U,const char*);
    SP_GL(LinkProgram,void,U);
    SP_GL(GetProgramiv,void,U,U,int*);
    SP_GL(UseProgram,void,U);
    SP_GL(GetUniformLocation,int,U,const char*);
    SP_GL(Uniform1i,void,int,int);
    SP_GL(Uniform2fv,void,int,int,const float*);
    SP_GL(Uniform3fv,void,int,int,const float*);
    SP_GL(Uniform4fv,void,int,int,const float*);
    SP_GL(GenTextures,void,int,U*);
    SP_GL(DeleteTextures,void,int,U*);
    SP_GL(ActiveTexture,void,U);
    SP_GL(BindTexture,void,U,U);
    SP_GL(TexParameteri,void,U,U,int);
    SP_GL(TexImage2D,void,U,int,int,int,int,int,U,U,const void*);
    SP_GL(TexSubImage2D,void,U,int,int,int,int,int,U,U,const void*);
    SP_GL(GetIntegerv,void,U,int*);
    SP_GL(Viewport,void,int,int,int,int);
    SP_GL(IsEnabled,Byte,U);
    SP_GL(Enable,void,U);
    SP_GL(Disable,void,U);
    SP_GL(BindBuffer,void,U,U);
    SP_GL(GetVertexAttribiv,void,U,U,int*);
    SP_GL(GetVertexAttribPointerv,void,U,U,void**);
    SP_GL(VertexAttribPointer,void,U,int,U,Byte,int,const void*);
    SP_GL(EnableVertexAttribArray,void,U);
    SP_GL(DisableVertexAttribArray,void,U);
    SP_GL(DrawArrays,void,U,int,int);
    SP_GL(GetError,U);
    SP_GL(PixelStorei,void,U,int);
#undef SP_GL
#undef SP_WIDE
    if(!playing) {
        DeleteTextures(2,tex[0]); DeleteTextures(2,tex[1]); DeleteProgram(program); program=width=0;
        if(packedProgram) { DeleteProgram(packedProgram); packedProgram=0; }
        return 0;
    }
    if(!program) {
        const char *src[]={
            "attribute vec2 p; \n#ifdef GL_FRAGMENT_PRECISION_HIGH\nvarying highp vec2 uv,at;\n#else\nvarying mediump vec2 uv,at;\n#endif\nuniform vec2 crop; void main(){gl_Position=vec4(p,0.,1.);at=p;uv=(p*vec2(.5,-.5)+.5)*crop;}",
            // The phone sends full range, BT.601.
            "\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float; varying highp vec2 uv,at;\n#else\nprecision mediump float; varying mediump vec2 uv,at;\n#endif\n"
            "uniform vec2 fade; uniform sampler2D luma,chroma; uniform vec3 bend; uniform vec4 last;"
            // last: the middle of the last point that is shown, of luma and of chroma. What lies behind it must not shine through
            // bend: half the width and height in radii of the corners, and one line of the screen in them; 0, 0, 1: not rounded
            "void main(){float y=texture2D(luma,min(uv,last.xy)).r;"
            "vec2 c=texture2D(chroma,min(uv,last.zw)).ra-.50196;"
            "gl_FragColor=vec4(y+1.402*c.y,y-.344*c.x-.714*c.y,y+1.772*c.x,1.-fade.x);"
            "float d=length(max((abs(at)-1.)*bend.xy+1.,0.));"
            "gl_FragColor.rgb*=bend.x>0.?clamp((1.-d)/bend.z+.5,0.,1.):1.;}"};
        auto link=[&](const char *fragment) -> U {
            U id=CreateProgram();
            if(!id) return 0;
            const char *sources[]={src[0],fragment};
            for(U i=0;i<2;i++) {
                U shader=CreateShader(i?0x8B30:0x8B31);
                ShaderSource(shader,1,sources+i,0); CompileShader(shader);
                AttachShader(id,shader); DeleteShader(shader);
            }
            BindAttribLocation(id,0,"p"); LinkProgram(id);
            int linked=0; GetProgramiv(id,0x8B82,&linked);
            if(!linked) { DeleteProgram(id); return 0; }
            return id;
        };
        program=link(src[1]);
        if(!program) return 135;
        if(!motion.copyOnly.get()) {
            packedProgram=link(native::fragment);
            if(!packedProgram) native::disable(L"shader");
        }
        GenTextures(2,tex[0]); GenTextures(2,tex[1]);
    }
    const bool fresh=motion.claim(Motion::Fresh,Motion::Drawing);
    const bool upload=fresh || motion.claim(Motion::Retained,Motion::Drawing);
    if(!upload && (!width || !cached)) return 0;
    const U vw=upload?motion.vw:width,vh=upload?motion.vh:height;
    const U texture=0xDE1, array=0x8892, unit=0x84C0;
    int viewport[4],prev,active,bound[2],buffer,align;
    GetIntegerv(0xBA2,viewport); GetIntegerv(0x8B8D,&prev);
    GetIntegerv(0x84E0,&active); GetIntegerv(0x8894,&buffer);
    GetIntegerv(0xCF5,&align); PixelStorei(0xCF5,1);
    U caps[]={0xBE2,0xB71,0xB90,0xC11,0xB44};
    Byte enabled[5];
    for(U i=0;i<5;i++) { enabled[i]=IsEnabled(caps[i]); Disable(caps[i]); }
    int attr[6]; void *ptr=0;
    U keys[]={0x8622,0x8623,0x8624,0x8625,0x886A,0x889F};
    for(U i=0;i<6;i++) GetVertexAttribiv(0,keys[i],attr+i);
    GetVertexAttribPointerv(0,0x8645,&ptr);
    static const float corners[]={-1,-1,1,-1,-1,1,1,1};
    BindBuffer(array,0); EnableVertexAttribArray(0);
    VertexAttribPointer(0,2,0x1406,0,0,corners);
    for(U i=0;i<2;i++) { ActiveTexture(unit+i); GetIntegerv(0x8069,bound+i); }
    const bool small=tile.get()!=0;
    const U now=GetTickCount(),will=willAt.get(),target=small ? shared::Tile : shared::Whole;
    if(width!=vw || height!=vh) { animation={}; allocated[0]=allocated[1]=cached=false; }
    width=vw; height=vh;
    animation.step(animate.get() ? target : 0,shared::tag(),fresh ? motion.outputTag : 0,fresh,will,now);
    blockTouch.put(animation.hold || animation.blend);
    redraw.put(animation.again);
    auto direct=[&]() -> bool {
        const auto &f=motion.frame;
        if(!packedProgram || motion.copyOnly.get()) return false;
        const U pitch=f.pitch;
#define OPTIONAL(n,r,...) static auto n=(r(*)(__VA_ARGS__))GetProcAddressW(lib,L"gl" L## #n); if(!n) { native::disable(L"gl" L## #n); return false; }
        OPTIONAL(Finish,void,void);
        OPTIONAL(GenFramebuffers,void,int,U*);
        OPTIONAL(DeleteFramebuffers,void,int,U*);
        OPTIONAL(BindFramebuffer,void,U,U);
        OPTIONAL(FramebufferTexture2D,void,U,U,U,U,int);
        OPTIONAL(CheckFramebufferStatus,U,U);
        OPTIONAL(ReadPixels,void,int,int,int,int,U,U,void*);
#undef OPTIONAL
        ActiveTexture(unit);
        U name=0;
        GenTextures(1,&name);
        if(!name) { GetError(); native::disable(L"texture"); return false; }
        BindTexture(texture,name);
        for(U k=0;k<4;k++) TexParameteri(texture,0x2800+k,k<2?0x2601:0x812F);
        auto image=native::acquire(lib,f);
        bool ok=!GetError() && image;
        UseProgram(packedProgram);
        const int mode=GetUniformLocation(packedProgram,"mode");
        float extent[]={(float)vw,(float)vh,(float)(pitch/4),(float)f.rows};
        const int area=GetUniformLocation(packedProgram,"extent");
        Uniform1i(GetUniformLocation(packedProgram,"image"),0);
        // Probe each buffer twice, including after OMX has reused its memory.
        if(ok && fresh && image->checks<2) {
            static Byte sample[32*8*4];
            int old=0; U target=0,fb=0;
            GetIntegerv(0x8CA6,&old);
            GenTextures(1,&target); GenFramebuffers(1,&fb);
            if(target && fb) {
                BindTexture(texture,target);
                TexParameteri(texture,0x2801,0x2600);
                TexImage2D(texture,0,0x1908,32,8,0,0x1908,0x1401,nullptr);
                BindFramebuffer(0x8D40,fb);
                FramebufferTexture2D(0x8D40,0x8CE0,texture,target,0);
                BindTexture(texture,name);
            }
            ok=target && fb && CheckFramebufferStatus(0x8D40)==0x8CD5 && !GetError();
            if(ok) {
                // Compare exact bytes. Linear filtering can blend neighbouring texels.
                TexParameteri(texture,0x2800,0x2600); TexParameteri(texture,0x2801,0x2600);
                const bool dither=IsEnabled(0xBD0);
                if(dither) Disable(0xBD0);
                Uniform4fv(area,1,extent); Uniform1i(mode,0);
                Viewport(0,0,32,8); DrawArrays(5,0,4);
                ReadPixels(0,0,32,8,0x1908,0x1401,sample);
                if(dither) Enable(0xBD0);
                TexParameteri(texture,0x2800,0x2601); TexParameteri(texture,0x2801,0x2601);
                const int match=native::compare(f,vw,vh,sample);
                ok=!GetError() && match>=0 && (!match || !native::order || match==native::order);
                if(ok && match) {
                    native::order=match;
                    ++image->checks;
                }
            }
            BindFramebuffer(0x8D40,old);
            DeleteFramebuffers(1,&fb); DeleteTextures(1,&target);
        }
        if(ok && native::order) {
            const U span=animation.area ? (U)shared::MainWidth : across.get();
            const U cut=!small && vw==shared::Canvas && span && span<vw ? span : vw;
            const U low=small && vh==shared::MainHeight ? (U)shared::TileHeight : vh;
            const bool both=vw==shared::Canvas || small;
            const float radius=small ? 33.f : 40.f;
            const float bend[]={both ? where.w/2/radius : 0.f,both ? where.h/2/radius : 0.f,1/radius};
            Uniform1i(mode,native::order);
            extent[0]=(float)cut; extent[1]=(float)low;
            Uniform2fv(GetUniformLocation(packedProgram,"crop"),1,extent);
            Uniform4fv(area,1,extent);
            Uniform3fv(GetUniformLocation(packedProgram,"bend"),1,bend);
            if(show) { Viewport(where.x,where.y,where.w,where.h); DrawArrays(5,0,4); }
        }
        // Never return client memory to OMX while the GPU might still read it.
        Finish();
        DeleteTextures(1,&name);
        if(GetError() || !ok) {
            native::disable(L"import, pixel check or draw");
            native::finishTrial(false);
            for(int i=0;i<8 && GetError();i++) {}
            return false;
        }
        if(native::trial==native::Trying && show && image->checks) {
            native::finishTrial(true);
            if(motion.copyOnly.get()) return false;
            ihu_log(L"[video] EGLImage verified, stride %u rows %u order %d",pitch,f.rows,native::order);
        }
        return native::order!=0;
    };
    // Keep using EGLImages between moves. Only ordinary textures can outlive
    // the borrowed frame while the two layouts are on screen together.
    const bool transition=animation.hold || animation.blend || (animation.area && will);
    const bool imported=upload && motion.frame.y && !transition && direct();
    if(imported) cached=false;
    else {
        const U front=animation.front;
        UseProgram(program);
        if(upload && (animation.upload || !cached)) {
            if(motion.frame.y) motion.pack();
            for(U i=0;i<2;i++) {
                ActiveTexture(unit+i); BindTexture(texture,tex[front][i]);
                U fmt=i?0x190A:0x1909;
                if(!allocated[front]) {
                    Uniform1i(GetUniformLocation(program,i?"chroma":"luma"),i);
                    for(U k=0;k<4;k++) TexParameteri(texture,0x2800+k,k<2?0x2601:0x812F);
                    TexImage2D(texture,0,fmt,vw>>i,vh>>i,0,fmt,0x1401,0);
                }
                TexSubImage2D(texture,0,0,0,vw>>i,vh>>i,fmt,0x1401,motion.pixels+i*vw*vh);
            }
            allocated[front]=cached=true;
        }
        auto draw=[&](U pair,U shape,Rect r,float fade) {
            for(U i=0;i<2;i++) { ActiveTexture(unit+i); BindTexture(texture,tex[pair][i]); }
            const bool compact=shape==shared::Tile;
            const U span=animation.area ? (U)shared::MainWidth : across.get();
            const U cut=!compact && vw==shared::Canvas && span && span<vw ? span : vw;
            const U low=compact && vh==shared::MainHeight ? (U)shared::TileHeight : vh;
            const float crop[]={(float)cut/vw,(float)low/vh},last[]={(cut-.5f)/vw,(low-.5f)/vh,(cut-1.f)/vw,(low-1.f)/vh};
            const bool both=vw==shared::Canvas || compact;
            const float radius=compact ? 33.f : 40.f;
            const float bend[]={both ? r.w/2/radius : 0.f,both ? r.h/2/radius : 0.f,1/radius},alpha[]={fade,0};
            Uniform2fv(GetUniformLocation(program,"crop"),1,crop);
            Uniform2fv(GetUniformLocation(program,"fade"),1,alpha);
            Uniform3fv(GetUniformLocation(program,"bend"),1,bend);
            Uniform4fv(GetUniformLocation(program,"last"),1,last);
            Viewport(r.x,r.y,r.w,r.h); DrawArrays(5,0,4);
        };
        if(show) {
            const U old=animation.old,shape=animation.tag[old]&3;
            if((animation.hold || animation.blend) && shape)
                draw(old,shape,fit(where,shape,animation.progress),0);
            static auto mix=(void(*)(U,U,U,U))GetProcAddressW(lib,L"glBlendFuncSeparate");
            if(animation.blend && mix) {
                int src,dst,srcAlpha,dstAlpha;
                GetIntegerv(0x80C9,&src); GetIntegerv(0x80C8,&dst);
                GetIntegerv(0x80CB,&srcAlpha); GetIntegerv(0x80CA,&dstAlpha);
                Enable(0xBE2); mix(0x302,0x303,0,1);
                draw(front,target,where,1.f-(now-animation.fade)/100.f);
                mix(src,dst,srcAlpha,dstAlpha); Disable(0xBE2);
            } else if(!animation.hold) {
                Rect r=animation.area && will ? fit(where,target,animation.progress) : where;
                draw(front,target,r,0);
            }
        }
    }
    U error=GetError();
    BindBuffer(array,attr[5]); VertexAttribPointer(0,attr[1],attr[3],attr[4],attr[2],ptr);
    if(!attr[0]) DisableVertexAttribArray(0);
    BindBuffer(array,buffer);
    for(U i=0;i<5;i++) if(enabled[i]) Enable(caps[i]);
    for(U i=0;i<2;i++) { ActiveTexture(unit+i); BindTexture(texture,bound[i]); }
    ActiveTexture(active); UseProgram(prev); PixelStorei(0xCF5,align);
    Viewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    if(upload) motion.ready.put(imported ? Motion::Retained : Motion::Empty);
    if(error) return error;
    if(fresh && show && animation.upload && !animation.hold) motion.drawn.put(motion.drawn.get()+1);
    return 0;
}
}
