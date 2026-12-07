#pragma once
#include <Arduino.h>

static const char AUTH_JS[] PROGMEM = R"JS((function(){
const K=[0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2];
const IV=[0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19];
const W=new Int32Array(64);
function blk(st,w){
 for(let i=0;i<16;i++)W[i]=w[i];
 for(let i=16;i<64;i++){const x=W[i-15],y=W[i-2];
  W[i]=(((x>>>7)|(x<<25))^((x>>>18)|(x<<14))^(x>>>3))+W[i-16]+(((y>>>17)|(y<<15))^((y>>>19)|(y<<13))^(y>>>10))+W[i-7]|0}
 let a=st[0],b=st[1],c=st[2],d=st[3],e=st[4],f=st[5],g=st[6],h=st[7];
 for(let i=0;i<64;i++){
  const t1=h+(((e>>>6)|(e<<26))^((e>>>11)|(e<<21))^((e>>>25)|(e<<7)))+((e&f)^(~e&g))+K[i]+W[i]|0;
  const t2=(((a>>>2)|(a<<30))^((a>>>13)|(a<<19))^((a>>>22)|(a<<10)))+((a&b)^(a&c)^(b&c))|0;
  h=g;g=f;f=e;e=d+t1|0;d=c;c=b;b=a;a=t1+t2|0}
 return [st[0]+a|0,st[1]+b|0,st[2]+c|0,st[3]+d|0,st[4]+e|0,st[5]+f|0,st[6]+g|0,st[7]+h|0]}
function digest(st,bytes,pre){
 const n=bytes.length,len=((n+9+63)>>6)<<6,p=new Uint8Array(len);
 p.set(bytes);p[n]=0x80;const bits=(pre+n)*8;
 p[len-4]=bits>>>24;p[len-3]=bits>>>16;p[len-2]=bits>>>8;p[len-1]=bits;
 const w=new Int32Array(16);
 for(let o=0;o<len;o+=64){for(let i=0;i<16;i++){const j=o+i*4;w[i]=(p[j]<<24)|(p[j+1]<<16)|(p[j+2]<<8)|p[j+3]}st=blk(st,w)}
 return st}
function bytes(st){const o=new Uint8Array(32);for(let i=0;i<8;i++){o[i*4]=st[i]>>>24;o[i*4+1]=st[i]>>>16;o[i*4+2]=st[i]>>>8;o[i*4+3]=st[i]}return o}
function pads(key){
 if(key.length>64)key=bytes(digest(IV,key,0));
 const wi=new Int32Array(16),wo=new Int32Array(16),k=new Uint8Array(64);k.set(key);
 for(let i=0;i<16;i++){const v=(k[i*4]<<24)|(k[i*4+1]<<16)|(k[i*4+2]<<8)|k[i*4+3];wi[i]=v^0x36363636;wo[i]=v^0x5c5c5c5c}
 return [blk(IV,wi),blk(IV,wo)]}
function hmac(key,msg){const [i,o]=pads(key);return bytes(digest(o,bytes(digest(i,msg,64)),64))}
function pbkdf2(pw,salt,rounds){
 const [si,so]=pads(pw),s=new Uint8Array(salt.length+4);s.set(salt);s[salt.length+3]=1;
 let u=digest(so,bytes(digest(si,s,64)),64);const out=u.slice(),w=new Int32Array(16);
 w[8]=0x80000000|0;w[15]=768;
 for(let r=1;r<rounds;r++){
  for(let i=0;i<8;i++)w[i]=u[i];
  const t=blk(si,w);for(let i=0;i<8;i++)w[i]=t[i];
  u=blk(so,w);for(let i=0;i<8;i++)out[i]^=u[i]}
 return bytes(out)}
const te=new TextEncoder();
function hex(b){return Array.from(b,x=>x.toString(16).padStart(2,'0')).join('')}
function rnd(n){const b=new Uint8Array(n);crypto.getRandomValues(b);return hex(b)}
function mac(key,msg){return hmac(te.encode(key),te.encode(msg))}
function seal(key,n,c,block,data){
 const out=new Uint8Array(data.length);
 for(let o=0;o<data.length;o+=32){const ks=mac(key,'shuttersdongle-seal:'+n+':'+c+':'+(block+o/32));
  for(let i=0;i<32&&o+i<data.length;i++)out[o+i]=data[o+i]^ks[i]}
 return hex(out)}
function unhex(h){const b=new Uint8Array(h.length/2);for(let i=0;i<b.length;i++)b[i]=parseInt(h.substr(i*2,2),16);return b}
async function challenge(){const ch=await(await fetch('/api/auth/challenge')).json();return {n:ch.n,c:rnd(16)}}
async function start(){const info=await(await fetch('/api/info')).json(),s=await challenge();s.mac=info.mac.toLowerCase();return s}
function key(pw,m){return hex(pbkdf2(te.encode(pw),te.encode('shuttersdongle:'+m),50000))}
function post(url,d){return fetch(url,{method:'POST',body:new URLSearchParams(d)})}
window.DongleAuth={
 check(pw,pw2){
  if(pw.length<10||pw.length>63)return 'Password must be 10 to 63 characters';
  if(!/^[\x20-\x7e]+$/.test(pw))return 'Password: letters, digits and symbols only';
  if(pw!==pw2)return 'Passwords do not match';
  if(pw==='shutters')return 'Choose a different password than the default one';
  return ''},
 async login(pw){const s=await start(),k=key(pw,s.mac);
  const r=await post('/api/login',{n:s.n,c:s.c,h:hex(mac(k,'shuttersdongle-web:'+s.n+':'+s.c))});
  if(r.ok)localStorage.setItem('sdk',hex(mac(k,'shuttersdongle-session:'+s.n+':'+s.c)));
  return r},
 async sealCfg(v){const sk=localStorage.getItem('sdk');if(!sk)throw new Error('login');
  const {n,c}=await challenge();
  const out=v.map((x,i)=>{if(!x)return '';const e=te.encode(x);if(e.length>95)throw new Error('long');
   const b=new Uint8Array(96);b.set(e);return seal(sk,n,c,i*3,b)});
  return {n:n,c:c,pass:out[0],pass2:out[1],mqtt_pass:out[2],h:hex(mac(sk,'shuttersdongle-cfg:'+n+':'+c+':'+out.join(':')))}},
 async setpw(old,pw){const s=await start(),k=key(old,s.mac),b=new Uint8Array(64);b.set(te.encode(pw));
  const p=seal(k,s.n,s.c,0,b);
  return post('/api/setpw',{n:s.n,c:s.c,p:p,h:hex(mac(k,'shuttersdongle-setpw:'+s.n+':'+s.c+':'+p))})}
};
})();
)JS";
