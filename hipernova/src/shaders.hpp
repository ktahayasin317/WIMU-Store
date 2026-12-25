// GLSL kaynakları. Masaüstünde GL 3.3, tarayıcıda WebGL2 (ES 3.0) ile aynı gövde kullanılır.
#pragma once

#if defined(PLATFORM_WEB)
#define GLSL_HEAD "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n"
#else
#define GLSL_HEAD "#version 330 core\n"
#endif

namespace glsl {

static const char* COMMON = R"(
uniform mat4 uVP;
uniform vec3 uCam;
uniform float uTime;
uniform float uBeat;      // vurus basinda 1, sonra soner
uniform float uHyper;
uniform vec3 uFog;
uniform float uFogK;
uniform vec3 uSkyA, uSkyB, uNeonA, uNeonB;
uniform vec3 uSunDir, uSunCol;
float h11(float p){ p = fract(p*.1031); p *= p+33.33; p *= p+p; return fract(p); }
float h13(vec3 p){ p = fract(p*.1031); p += dot(p, p.zyx+31.32); return fract((p.x+p.y)*p.z); }
float h12(vec2 p){ vec3 q = fract(vec3(p.xyx)*.1031); q += dot(q, q.yzx+33.33); return fract((q.x+q.y)*q.z); }
float vnoise(vec3 x){ vec3 i=floor(x), f=fract(x); f=f*f*(3.-2.*f);
  return mix(mix(mix(h13(i),h13(i+vec3(1,0,0)),f.x),mix(h13(i+vec3(0,1,0)),h13(i+vec3(1,1,0)),f.x),f.y),
             mix(mix(h13(i+vec3(0,0,1)),h13(i+vec3(1,0,1)),f.x),mix(h13(i+vec3(0,1,1)),h13(i+vec3(1,1,1)),f.x),f.y),f.z); }
vec3 hue(float h){ return clamp(abs(mod(h*6.+vec3(0,4,2),6.)-3.)-1.,0.,1.); }
vec3 env(vec3 d){
  vec3 c = mix(uSkyA, uSkyB, smoothstep(-.5,.9,d.y+.35*d.x));
  float s = max(dot(d,uSunDir),0.);
  return c*1.6 + uSunCol*(pow(s,6.)*.35 + pow(s,90.)*3.);
}
vec3 fogMix(vec3 c, float dist){ float f = 1.-exp(-pow(dist*uFogK,1.6)); return mix(c,uFog,f); }
)";

// ---- nesneler (örneklenmiş) ----
static const char* OBJ_VS = R"(
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNor;
layout(location=2) in vec3 aBary;
layout(location=3) in float aMat;
layout(location=4) in vec4 iA;
layout(location=5) in vec4 iB;
layout(location=6) in vec4 iC;
layout(location=7) in vec4 iCol;
layout(location=8) in vec4 iPar;
out vec3 vW; out vec3 vN; out vec3 vBary; out vec3 vL; out vec3 vScale;
flat out vec4 vCol; flat out vec4 vPar; flat out float vMat;
void main(){
  vec3 w = iA.xyz*aPos.x + iB.xyz*aPos.y + iC.xyz*aPos.z + vec3(iA.w,iB.w,iC.w);
  vec3 s2 = max(vec3(dot(iA.xyz,iA.xyz),dot(iB.xyz,iB.xyz),dot(iC.xyz,iC.xyz)),vec3(1e-8));
  vN = iA.xyz*(aNor.x/s2.x) + iB.xyz*(aNor.y/s2.y) + iC.xyz*(aNor.z/s2.z);
  vScale = sqrt(s2);
  vW = w; vBary = aBary; vL = aPos; vCol = iCol; vPar = iPar; vMat = aMat;
  gl_Position = uVP*vec4(w,1.);
}
)";

static const char* OBJ_FS = R"(
in vec3 vW; in vec3 vN; in vec3 vBary; in vec3 vL; in vec3 vScale;
flat in vec4 vCol; flat in vec4 vPar; flat in float vMat;
out vec4 o;
float edge(float px){ vec3 d = fwidth(vBary)+1e-5; vec3 a = smoothstep(d*.35, d*px, vBary); return 1.-min(min(a.x,a.y),a.z); }
void main(){
  int kind = int(vPar.x+.5);
  vec3 V = uCam-vW; float dist = length(V); V /= max(dist,1e-4);
  vec3 N = normalize(vN); if(dot(N,V)<0.) N = -N;
  vec3 R = reflect(-V,N);
  float ndv = max(dot(N,V),0.), fr = pow(1.-ndv,4.);
  float px = clamp(90./max(dist,1.),1.2,4.5);
  vec3 col = vCol.rgb; float e = vCol.a; vec3 c;
  float dl = max(dot(N,uSunDir),0.);
  if(kind==0){            // koyu govde + neon kenar
    c = col*.05 + env(R)*(.10+.5*fr) + col*uSunCol*dl*.12;
    c += col*edge(px)*e;
  } else if(kind==1){     // kristal
    vec3 rr = refract(-V,N,.72);
    vec3 sz = vL*vScale/max(1.,vScale.y*.35);
    float in1 = vnoise(sz*1.3+rr*2.5+vPar.y*9.);
    float in2 = pow(vnoise(sz*3.1-rr*4.+vPar.y*5.),3.);
    c = col*(.10+.55*in1*in1)*e*.55 + env(R)*(.25+1.1*fr) + col*in2*e*1.1;
    c += mix(col,vec3(1.),.45)*edge(px*.9)*e*.9 + col*fr*e*.9;
    c += vec3(1.)*pow(max(dot(R,uSunDir),0.),40.)*1.8;
  } else if(kind==2){     // gokdelen: pencereler
    vec3 p = vL*vScale; vec3 an = abs(normalize(vN/ max(vScale,vec3(1e-3))));
    vec3 ln = abs(vec3(dot(vN,vec3(1,0,0)),0.,0.));
    vec2 q = (abs(vL.x)>.499) ? p.zy : p.xy;
    vec2 cell = vec2(1.7,2.4); vec2 id = floor(q/cell), f = fract(q/cell);
    float w = step(.18,f.x)*step(f.x,.82)*step(.25,f.y)*step(f.y,.75);
    float rnd = h12(id+vPar.y*131.);
    float on = step(.62,rnd)*(.35+.65*h12(id*1.7+3.));
    float fade = clamp(1.-fwidth(q.y)*.55,0.,1.);
    float top = step(.499,abs(vL.y));
    vec3 wc = mix(uNeonA,uNeonB,step(.5,h12(id.yy+vPar.y*7.)));
    wc = mix(wc,vec3(1.,.8,.55),.35);
    float eq = smoothstep(0.,.02,(uBeat*.5+.35+.3*sin(vPar.y*40.))-(vL.y+.5));
    c = col*.02 + env(R)*(.05+.35*fr);
    c += wc*mix(.10,w*on,fade)*(1.-top)*(.65+.9*eq*step(.9,rnd+.25));
    c += col*edge(px*.8)*e*(.6+.5*uBeat);
  } else if(kind==3){     // tehlike duvari
    vec3 p = vL*vScale;
    float st = abs(fract((p.x+p.y)*.32 - uTime*.55)-.5)*2.;
    float aa = fwidth(st)*1.2; float band = smoothstep(.55-aa,.55+aa,st);
    c = col*.06 + env(R)*(.06+.4*fr);
    c += col*band*(.42+.35*uBeat)*e*.4;
    c += mix(col,vec3(1.),.35)*edge(px*1.25)*e;
    c += col*smoothstep(.35,.5,abs(vL.y))*.25*e;
  } else if(kind==4){     // saf isik
    c = col*e*(.55+.45*ndv) + vec3(1.)*pow(ndv,5.)*e*.35;
  } else if(kind==5){     // gemi
    vec3 base = vec3(.62,.66,.75); float metal=.35, gl=0.;
    if(vMat<.5) base = col; else if(vMat<1.5) base = vec3(.72,.75,.82);
    else if(vMat<2.5) { base = vec3(.045,.05,.07); metal=.6; }
    else if(vMat<3.5) { base = vec3(0.); gl=1.; }
    else { base = vec3(.01,.02,.05); metal=1.; }
    float spec = pow(max(dot(R,uSunDir),0.),50.)*2.2;
    vec3 amb = mix(uSkyA,uSkyB,N.y*.5+.5)*1.3+.10;
    c = base*(amb*1.1 + uSunCol*dl*1.0 + vec3(.26,.28,.34)*max(N.y,0.) + vec3(.34,.36,.42)*ndv) + env(R)*(metal*.35+.9*fr) + uSunCol*spec*.8;
    c *= 1.-.55*edge(1.5)*(1.-gl);
    vec3 acc = mix(vPar.yzw, hue(fract(uTime*.9+vL.z*.25)), uHyper);
    c += acc*gl*(3.2+1.6*uBeat+3.*uHyper);
    c += acc*fr*(.55+1.8*uHyper);
    c = mix(c,vec3(3.),e);
  } else {                // boss zirhi
    float pan = edge(px);
    c = vec3(.035,.03,.05) + env(R)*(.22+.8*fr) + col*dl*.18;
    float v = vnoise(vL*vScale*.8+uTime*.35);
    c += col*smoothstep(.62,.7,v)*1.5*e*.35;
    c += col*pan*e*.8;
    c = mix(c,vec3(2.8,2.6,2.8),vPar.y);
  }
  c = fogMix(c,dist);
  o = vec4(c,1.);
}
)";

// ---- yol ----
static const char* ROAD_VS = R"(
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNor;
layout(location=2) in vec2 aUV;
layout(location=3) in float aSolid;
uniform vec3 uOff;
out vec3 vW; out vec3 vN; out vec2 vUV; out float vS;
void main(){ vW=aPos+uOff; vN=aNor; vUV=aUV; vS=aSolid; gl_Position=uVP*vec4(vW,1.); }
)";
static const char* ROAD_FS = R"(
in vec3 vW; in vec3 vN; in vec2 vUV; in float vS;
uniform float uPS;        // geminin konumu (parca kaymasi cikarilmis)
uniform float uTop;       // 1 yuzey, 0 govde
uniform vec4 uPulse[4];   // s, x, yaricap, guc
uniform float uDanger;
out vec4 o;
float ln(float v, float per, float w){ float d=abs(fract(v/per+.5)-.5)*per; float a=fwidth(v); return (1.-smoothstep(w,w+a*1.5+.002,d))*clamp(1.6-a*4./per,0.,1.); }
void main(){
  if(vS<.5) discard;
  vec3 V=uCam-vW; float dist=length(V); V/=dist;
  vec3 N=normalize(vN); float ndv=dot(N,V);
  float rel=vUV.y-uPS;
  float lip = smoothstep(.62,.5,vS)*4.;
  vec3 na = mix(uNeonA, hue(fract(rel*.006-uTime*.8)), uHyper);
  vec3 nb = mix(uNeonB, hue(fract(rel*.006-uTime*.8+.4)), uHyper);
  if(uTop<.5){
    if(ndv<0. && vUV.x>90.) discard;
    float rail = step(vUV.x,50.);
    float run = pow(fract(vUV.y/46.-uTime*1.7),7.);
    vec3 c = rail>.5 ? na*(.75+.9*uBeat+4.5*run) : vec3(.02,.02,.035)+env(reflect(-V,N))*.18 + nb*ln(vUV.y,16.,.12)*1.6;
    o=vec4(fogMix(c+nb*lip,dist),1.); return;
  }
  float ax=abs(vUV.x);
  float fr=pow(1.-clamp(abs(ndv),0.,1.),3.);
  vec3 c = vec3(.010,.011,.022);
  // izgara
  float gx=ln(vUV.x-2.,4.,.035), gy=ln(vUV.y,8.,.05);
  float wave=pow(max(0.,1.-abs(fract(rel/110.-uTime*.9)-.5)*7.),2.);
  c += na*gx*(.55+1.5*wave) + nb*gy*(.42+1.1*uBeat+1.6*wave);
  // altigen doku
  vec2 q=vUV*.62; vec2 r=vec2(1.,1.732); vec2 a1=mod(q,r)-r*.5, b1=mod(q-r*.5,r)-r*.5;
  vec2 g=dot(a1,a1)<dot(b1,b1)?a1:b1; g=abs(g); float hx=max(dot(g,normalize(r)),g.x);
  float ha=fwidth(hx); c += na*smoothstep(.5-.035-ha,.5,hx)*.13*clamp(1.-ha*5.,0.,1.);
  // kenar isigi
  c += na*(exp(-(10.-ax)*2.6)*.8+exp(-(10.-ax)*.5)*.09);
  vec3 R=reflect(-V,N);
  c += env(R)*(.05+.60*fr);
  c += nb*lip;
  for(int i=0;i<4;i++){ if(uPulse[i].w>0.){ float d=abs(length(vec2(rel-uPulse[i].x,vUV.x-uPulse[i].y))-uPulse[i].z); c+=mix(na,vec3(1.),.4)*uPulse[i].w*exp(-d*d*.35)*2.6; } }
  c = mix(c, c*vec3(1.6,.35,.35)+vec3(.10,0.,.01), uDanger);
  float alpha = mix(.90,.62,fr);
  float f=1.-exp(-pow(dist*uFogK,1.6));
  o=vec4(mix(c,uFog,f), mix(alpha,1.,f));
}
)";

// ---- gökyüzü ----
static const char* QUAD_VS = R"(
layout(location=0) in vec2 aPos;
out vec2 vT;
void main(){ vT=aPos*.5+.5; gl_Position=vec4(aPos,0.,1.); }
)";
static const char* NEB_FS = R"(
in vec2 vT; out vec4 o;
uniform vec3 uR,uU,uF; uniform vec2 uTan;
uniform vec3 uCloudA,uCloudB; uniform float uDrift;
float fbm(vec3 p){ float a=.5,s=0.; for(int i=0;i<5;i++){ s+=a*vnoise(p); p=p*2.03+vec3(1.7,9.2,3.1); a*=.5; } return s; }
void main(){
  vec2 q=(vT*2.-1.)*uTan; vec3 d=normalize(uF+uR*q.x+uU*q.y);
  vec3 p=d*2.3+vec3(0.,uDrift*.02,0.);
  float w=fbm(p*1.1+4.); float n=fbm(p+w*1.7); float m=fbm(p*2.2-w*1.2+7.);
  vec3 c=mix(uSkyA,uSkyB,smoothstep(-.6,.8,d.y+.3*d.x));
  c+=uCloudA*pow(smoothstep(.42,.85,n),1.6)*1.5;
  c+=uCloudB*pow(smoothstep(.48,.9,m),2.)*1.4;
  c*=.55+.75*smoothstep(.25,.65,w);
  o=vec4(c,1.);
}
)";
static const char* SKY_FS = R"(
in vec2 vT; out vec4 o;
uniform sampler2D uNeb;
uniform vec3 uR,uU,uF; uniform vec2 uTan;
uniform vec3 uSR,uSU; uniform int uObj; uniform float uObjA; uniform float uWarp;
float stars(vec3 d,float sc,float th){ vec3 p=d*sc,i=floor(p),f=fract(p)-.5; float h=h13(i); vec3 of=(vec3(h13(i+7.),h13(i+13.),h13(i+29.))-.5)*.6;
  float r=length(f-of); float tw=.6+.4*sin(uTime*3.+h*90.); return step(th,h)*smoothstep(.12,.0,r)*tw*(.4+1.6*h13(i+3.)); }
void main(){
  vec2 q=(vT*2.-1.)*uTan; vec3 d=normalize(uF+uR*q.x+uU*q.y);
  vec3 c=texture(uNeb,vT).rgb;
  float sd=dot(d,uSunDir);
  float occ=0.; vec3 ob=vec3(0.);
  if(sd>.05){
    vec2 p=vec2(dot(d,uSR),dot(d,uSU))/sd; float r=length(p); float aa=.0025;
    if(uObj==0){          // sentez gunesi
      float R=.40; float disc=smoothstep(R+aa,R-aa,r);
      float y=(p.y/R+1.)*.5; vec3 g=mix(vec3(1.,.02,.42),vec3(1.,.50,.06),smoothstep(.15,.95,y));
      float bar=p.y<.12*R? smoothstep(.0,.02,abs(fract((p.y/R)*5.5+uTime*.12)-.5)-(.02+.24*clamp(.3-p.y/R,0.,1.2)*.75)) : 1.;
      ob=g*.82*bar; occ=disc*mix(.0,1.,bar);
      c+=vec3(1.,.12,.45)*exp(-max(r-R,0.)*5.5)*.42*(1.+.25*uBeat)*(1.-disc);
    } else if(uObj==1){   // halkali gezegen
      float R=.30; vec2 pr=mat2(.92,-.39,.39,.92)*p; float z=sqrt(max(R*R-r*r,0.));
      vec3 n=vec3(p,z)/R; float li=pow(max(dot(n,normalize(vec3(-.6,.55,.5))),0.),.8);
      float bn=vnoise(vec3(pr.y*22.,pr.x*3.,1.)); vec3 sc=mix(uNeonB,uNeonA,bn)*.9;
      float disc=smoothstep(R+aa,R-aa,r); ob=sc*(li*.75+.02)+uNeonA*pow(1.-clamp(z/R,0.,1.),3.)*.45;
      float e=length(vec2(pr.x,pr.y*4.2)); float ring=smoothstep(.40,.42,e)*smoothstep(.72,.69,e)*(.35+.65*step(.35,fract(e*21.)))*(.5+.5*vnoise(vec3(e*60.,0.,2.)));
      float front=step(pr.y,0.); float rs=ring*mix(1.-disc,1.,front);
      c+=uNeonA*exp(-max(r-R,0.)*7.)*.35;
      ob=mix(ob,mix(uNeonB,vec3(1.),.3)*.55,rs); occ=max(disc,rs*.85);
    } else if(uObj==2){   // dev yildiz
      float an=atan(p.y,p.x); float R=.27; float n=vnoise(vec3(p*9.,uTime*.35)); float n2=vnoise(vec3(p*24.,uTime*.6));
      float fl=vnoise(vec3(cos(an)*3.,sin(an)*3.,uTime*.3-r*3.));
      float disc=smoothstep(R+aa,R-aa,r); ob=mix(vec3(1.,.22,.02),vec3(1.,.72,.25),n*.6+n2*.5)*1.25; occ=disc;
      c+=vec3(1.,.42,.10)*(exp(-max(r-R,0.)*5.5)*1.1+exp(-max(r-R,0.)*(9.-6.*fl))*fl*1.3);
    } else if(uObj==3){   // buz ayi + aurora
      float R=.26; float z=sqrt(max(R*R-r*r,0.)); vec3 n=vec3(p,z)/R; float li=max(dot(n,normalize(vec3(.65,.4,.55))),0.);
      float cr=vnoise(n*5.)+.5*vnoise(n*13.); float disc=smoothstep(R+aa,R-aa,r);
      ob=vec3(.62,.86,1.)*(li*(.55+.7*cr)+.02); occ=disc; c+=vec3(.3,.75,1.)*exp(-max(r-R,0.)*7.)*.45;
    } else {              // kara delik
      float R=.19; vec2 pr=mat2(.96,-.28,.28,.96)*p; float rr=length(pr);
      float ph=smoothstep(.022,.0,abs(rr-R*1.13)); float sh=smoothstep(R*1.08+aa,R*1.08-aa,rr);
      vec2 dk=vec2(pr.x,pr.y*5.2); float e=length(dk); float an=atan(dk.y,dk.x);
      float sw=vnoise(vec3(e*13.-uTime*.5,cos(an+uTime*.8-e*3.)*3.,sin(an+uTime*.8-e*3.)*3.));
      float disk=smoothstep(R*1.35,R*1.7,e)*smoothstep(.86,.35,e)*(.35+1.2*sw);
      float front=smoothstep(.004,-.004,pr.y); disk*=max(front,1.-sh);
      float halo=smoothstep(R*1.2,R*1.45,rr)*smoothstep(R*2.4,R*1.5,rr)*(.3+.9*vnoise(vec3(rr*20.,pr*3.+uTime*.2)))*.8;
      vec3 hot=mix(vec3(1.,.32,.08),vec3(1.,.9,.75),smoothstep(.7,.25,e)); float dop=1.+.7*sin(an+3.14159);
      c*=1.-smoothstep(.75,.2,rr)*.75;
      c=mix(c,vec3(0.),sh); c+=vec3(1.,.75,.5)*ph*2.6*(1.-0.*front)+hot*(disk*1.9*dop+halo*.9);
    }
    c=mix(c,ob,occ*uObjA);
  }
  if(uObj==3){ float a=vnoise(vec3(d.x*3.,d.z*3.,uTime*.12)); float y=d.y*.5+d.x*.2; float cu=pow(max(0.,1.-abs(y-.18-a*.25)*4.5),2.)*(.35+.65*vnoise(vec3(d.x*26.,d.z*26.,uTime*.5))); c+=mix(vec3(.05,1.,.6),vec3(.45,.25,1.),a)*cu*.65; }
  float st=stars(d,55.,.93)+stars(d.zxy,95.,.95)*.7;
  c+=vec3(.85,.92,1.)*st*(1.-occ)*(uObj==4? smoothstep(.2,.3,1.-max(sd-.955,0.)*20.):1.)*1.5;
  c+=mix(uNeonA,uNeonB,.5)*uWarp*pow(max(dot(d,uF),0.),14.)*1.6;
  o=vec4(c,1.);
}
)";

// ---- parçacıklar ----
static const char* PART_VS = R"(
layout(location=0) in vec2 aPos;
layout(location=4) in vec4 iA;   // konum, boyut
layout(location=5) in vec4 iB;   // hiz, uzama
layout(location=6) in vec4 iC;   // renk
uniform mat4 uV; uniform mat4 uP; uniform vec3 uCamVel;
out vec2 vT; out vec4 vC;
void main(){
  vec4 c=uV*vec4(iA.xyz,1.); vec3 v=(uV*vec4(iB.xyz-uCamVel,0.)).xyz*iB.w;
  // hareket izi: hizin goruntu duzlemindeki izdusumu (perspektif dahil)
  vec2 sv = v.xy - c.xy*(v.z/min(c.z,-.5));
  float L=length(sv); L=min(L,26.); vec2 dir = L>1e-4? normalize(sv):vec2(0.,1.); vec2 sd=vec2(-dir.y,dir.x);
  float sz=iA.w;
  c.xy += sd*aPos.x*sz + dir*aPos.y*(sz+L*.5);
  gl_Position=uP*c; vT=aPos; vC=iC; vC.a*= sz/(sz+L*.35);
  vC.a*=smoothstep(.6,3.,-c.z);
}
)";
static const char* PART_FS = R"(
in vec2 vT; in vec4 vC; out vec4 o;
void main(){ float r=dot(vT,vT); if(r>1.) discard; float g=1.-r; g*=g; o=vec4(vC.rgb*(g+pow(g,6.)*1.6),vC.a*g); }
)";

// ---- şeritler: izler, ışınlar, rampalar, kapılar ----
static const char* RIB_VS = R"(
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aCol;
layout(location=2) in vec2 aUV;
layout(location=3) in float aMode;
out vec4 vC; out vec2 vT; out float vD; flat out float vM;
void main(){ vC=aCol; vT=aUV; vM=aMode; vD=length(aPos-uCam); gl_Position=uVP*vec4(aPos,1.); }
)";
static const char* RIB_FS = R"(
in vec4 vC; in vec2 vT; in float vD; flat in float vM; out vec4 o;
void main(){
  int m=int(vM+.5); vec3 c=vC.rgb; float a=vC.a;
  if(m==0){ float x=1.-abs(vT.x); a*=x*x; c+=vC.rgb*pow(max(x,0.),8.)*1.5; }
  else if(m==1){ float x=1.-abs(vT.x); a*=pow(max(x,0.),1.5); c=c*(.8+.4*vnoise(vec3(vT.y*.4-uTime*22.,vT.x*2.,uTime*9.)))+vec3(1.)*pow(max(x,0.),7.)*2.; }
  else if(m==2){ float v=fract(vT.y*.32+abs(vT.x)*.55-uTime*2.6); a*=smoothstep(.40,.5,v)*(1.-smoothstep(.86,.95,v))*smoothstep(1.,.93,abs(vT.x)); }
  else if(m==3){ float r=length(vT); if(r>1.) discard; float an=atan(vT.y,vT.x); float sw=vnoise(vec3(cos(an+r*5.-uTime*3.)*2.,sin(an+r*5.-uTime*3.)*2.,r*5.-uTime*2.2));
    a*=(.25+.9*pow(sw,2.))*smoothstep(1.,.86,r)+smoothstep(.10,.0,abs(r-.94))*.9; c+=vec3(1.)*pow(max(1.-r,0.),3.)*.6; }
  else if(m==4){ float r=length(vT); a*=smoothstep(.80,.96,r)*smoothstep(1.,.97,r); }
  else if(m==5){ a*=.35+.65*step(.5,fract(vT.y*.25-uTime*3.))*step(abs(vT.x),.94)+smoothstep(.9,.98,abs(vT.x)); }
  else if(m==6){ a*=pow(1.-clamp(vT.y,0.,1.),2.); }
  else { float r=length(vT); if(r>1.) discard; a*=pow(1.-r,2.); }
  a*=exp(-pow(vD*uFogK,1.6)*.8);
  o=vec4(c*a,1.);
}
)";

// ---- son işlem ----
static const char* DOWN_FS = R"(
in vec2 vT; out vec4 o; uniform sampler2D uT; uniform sampler2D uUI; uniform vec2 uPx; uniform float uFirst;
vec3 s(vec2 d){ return min(texture(uT,vT+d*uPx).rgb,vec3(24.)); }
void main(){
  vec3 a=s(vec2(-2,2)),b=s(vec2(0,2)),c=s(vec2(2,2)),d=s(vec2(-2,0)),e=s(vec2(0)),f=s(vec2(2,0)),g=s(vec2(-2,-2)),h=s(vec2(0,-2)),i=s(vec2(2,-2));
  vec3 j=s(vec2(-1,1)),k=s(vec2(1,1)),l=s(vec2(-1,-1)),m=s(vec2(1,-1));
  vec3 r=e*.125+(a+c+g+i)*.03125+(b+d+f+h)*.0625+(j+k+l+m)*.125;
  if(uFirst>.5){ float br=max(r.r,max(r.g,r.b)); float kn=clamp(br-.55,0.,1.); kn=kn*kn*.5; r*=max(kn,br-.95)/max(br,1e-4); r+=texture(uUI,vT).rgb*.30; }
  o=vec4(r,1.);
}
)";
static const char* UP_FS = R"(
in vec2 vT; out vec4 o; uniform sampler2D uT; uniform vec2 uPx; uniform float uK;
vec3 s(float x,float y){ return texture(uT,vT+vec2(x,y)*uPx).rgb; }
void main(){ vec3 r=s(0.,0.)*4.+(s(-1.,0.)+s(1.,0.)+s(0.,-1.)+s(0.,1.))*2.+s(-1.,-1.)+s(1.,-1.)+s(-1.,1.)+s(1.,1.); o=vec4(r/16.*uK,1.); }
)";
static const char* COMP_FS = R"(
in vec2 vT; out vec4 o; uniform sampler2D uT; uniform sampler2D uB;
uniform vec2 uCtr; uniform float uRadial,uChroma,uGlitch,uFlash,uDesat,uAspect,uExpo; uniform vec3 uFlashCol,uTint;
uniform vec4 uShock[3];
vec3 aces(vec3 x){ return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.); }
void main(){
  vec2 t=vT;
  if(uGlitch>0.){ float l=floor(t.y*38.); float r=h12(vec2(l,floor(uTime*28.))); t.x+=(r-.5)*.10*uGlitch*step(.55,r); }
  for(int i=0;i<3;i++) if(uShock[i].w>0.){ vec2 d=t-uShock[i].xy; d.x*=uAspect; float r=length(d); float x=r-uShock[i].z; t-=normalize(d+1e-5)*vec2(1./uAspect,1.)*exp(-x*x*420.)*uShock[i].w*.035*sin(clamp(x*28.,-3.14,3.14)); }
  vec2 dir=t-uCtr; float ed=dot(dir,dir);
  vec3 c=vec3(0.); float jit=h12(gl_FragCoord.xy+fract(uTime)*61.);
  float rad=uRadial*smoothstep(.0,.35,ed);
  if(rad>.002){ float w=0.; for(int i=0;i<9;i++){ float k=(float(i)+jit)/9.; vec2 u=t-dir*k*rad; float ca=uChroma*ed*(1.+k); 
      c+=vec3(texture(uT,u-dir*ca).r,texture(uT,u).g,texture(uT,u+dir*ca).b); w+=1.; } c/=w; }
  else { float ca=uChroma*ed; c=vec3(texture(uT,t-dir*ca).r,texture(uT,t).g,texture(uT,t+dir*ca).b); }
  c+=texture(uB,t).rgb*.95;
  c*=uExpo*uTint;
  float lum=dot(c,vec3(.3,.59,.11)); c=mix(c,vec3(lum)*vec3(1.05,.85,.85),uDesat);
  c=aces(c*.92);
  c=pow(c,vec3(1./1.12));
  vec2 v=vT-.5; c*=1.-dot(v,v)*.95;
  c=mix(c,uFlashCol,uFlash);
  c+=(jit-.5)*.022;
  o=vec4(c,1.);
}
)";
static const char* FINAL_FS = R"(
in vec2 vT; out vec4 o; uniform sampler2D uT; uniform sampler2D uUI; uniform vec2 uPx;
float L(vec3 c){ return dot(c,vec3(.299,.587,.114)); }
void main(){
  vec3 m=texture(uT,vT).rgb; float lm=L(m);
  float a=L(texture(uT,vT+vec2(-1,-1)*uPx).rgb),b=L(texture(uT,vT+vec2(1,-1)*uPx).rgb),c=L(texture(uT,vT+vec2(-1,1)*uPx).rgb),d=L(texture(uT,vT+vec2(1,1)*uPx).rgb);
  float mn=min(lm,min(min(a,b),min(c,d))),mx=max(lm,max(max(a,b),max(c,d)));
  vec3 r=m;
  if(mx-mn>max(.04,mx*.1)){
    vec2 dir=vec2(-((a+b)-(c+d)),(a+c)-(b+d)); float red=max((a+b+c+d)*.03125,.0078);
    dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+red),-8.,8.)*uPx;
    vec3 A=.5*(texture(uT,vT+dir*(-.1667)).rgb+texture(uT,vT+dir*.1667).rgb);
    vec3 B=A*.5+.25*(texture(uT,vT-dir*.5).rgb+texture(uT,vT+dir*.5).rgb); float lb=L(B);
    r=(lb<mn||lb>mx)?A:B;
  }
  vec4 u=texture(uUI,vT);
  o=vec4(r*(1.-u.a)+u.rgb,1.);
}
)";
}  // namespace glsl
