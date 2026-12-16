import 'reflect-metadata';
import * as x509 from '@peculiar/x509';
const bytes=s=>new TextEncoder().encode(s);
export const hex=(a,sep='')=>Array.from(a,n=>n.toString(16).padStart(2,'0')).join(sep);
const unhex=s=>Uint8Array.from(s.replaceAll(':','').match(/../g),v=>parseInt(v,16));
const b64=a=>btoa(String.fromCharCode(...new Uint8Array(a)));
const der=p=>Uint8Array.from(atob(p.replace(/-----[^\n]+-----|\s/g,'')),c=>c.charCodeAt(0));
const random=n=>crypto.getRandomValues(new Uint8Array(n));
const ec={name:'ECDSA',namedCurve:'P-256'};
const sign={name:'ECDSA',hash:'SHA-256'};
const keys=()=>crypto.subtle.generateKey(ec,true,['sign','verify']);
const pem=async k=>'-----BEGIN '+'PRIVATE KEY-----\n'+b64(await crypto.subtle.exportKey('pkcs8',k)).match(/.{1,64}/g).join('\n')+'\n-----END PRIVATE KEY-----\n';
export const sha=async a=>hex(new Uint8Array(await crypto.subtle.digest('SHA-256',a)));
export const profiles={range:'ESP32',c3:'ESP32-C3',s3:'ESP32-S3','s3-n16r8':'ESP32-S3'};
export function checkPair(p){
 if(!Object.hasOwn(profiles,p.target)||p.MASTER===p.ROVER)throw Error('Check profile and distinct boards');
 for(const m of [p.MASTER,p.ROVER])if(!/^([0-9a-f]{2}:){5}[0-9a-f]{2}$/.test(m)||!unhex(m).some(Boolean)||(unhex(m)[0]&1))throw Error('Invalid station address');
 if(!/^[\w-]{1,32}$/.test(p.SSID)||!/^[\w-]{8,63}$/.test(p.PASS)||!/^Basic [A-Za-z0-9+/]{40}$/.test(p.dashAuth))throw Error('Invalid pair credentials');
 return p;
}
export async function createPair(target,MASTER,ROVER){
 const tls=await keys();
 const cert=await x509.X509CertificateGenerator.createSelfSigned({
  serialNumber:'01'+hex(random(15)),name:'CN=RangePair local dashboard',keys:tls,
  notBefore:new Date(Date.now()-86400000),notAfter:new Date(Date.now()+315360000000),
  signingAlgorithm:sign,extensions:[new x509.BasicConstraintsExtension(false),
   new x509.SubjectAlternativeNameExtension([{type:'ip',value:'192.168.4.1'},{type:'ip',value:'192.168.5.1'}])]
 });
 const password=hex(random(12));
 return checkPair({target,MASTER,ROVER,SSID:'RangePair-'+ROVER.replaceAll(':','').slice(-4).toUpperCase(),
  PASS:'RangePair-Setup',PMK:hex(random(16)),LMK:hex(random(16)),authKey:hex(random(32)),
  dashPin:await sha(cert.rawData),dashCert:cert.toString('pem').replace(/\r/g,'')+'\n',
  dashKey:await pem(tls.privateKey),dashAuth:'Basic '+btoa('admin:'+password),
  updateKey:'00'.repeat(65)});
}
export async function assemble(pair,meta,original,legacy=false){
 checkPair(pair);
 if(pair.target!==meta.target||await sha(original)!==meta.sha256)throw Error('Incorrect or damaged firmware template.');
 const factory=new Uint8Array(original).slice(),app=factory.subarray(65536);
 if(app.length<1024||app.length>(meta.target==='s3-n16r8'?0x640000:0x140000))throw Error('Application does not fit the update slot.');
 if(app[0]!==233||app[23]!==1||await sha(app.subarray(0,-32))!==hex(app.subarray(-32)))throw Error('Invalid ESP application digest.');
 if(new TextDecoder().decode(app.slice(meta.offset,meta.offset+27))!=='RangePairProvisioningAreaV1')throw Error('Missing provisioning slot.');
 if(await sha(der(pair.dashCert))!==pair.dashPin)throw Error('Incorrect dashboard fingerprint.');
 const proof=bytes('RangePair key check');
 const tlsPub=await new x509.X509Certificate(pair.dashCert).publicKey.export(ec,['verify']);
 const tlsKey=await crypto.subtle.importKey('pkcs8',der(pair.dashKey),ec,false,['sign']);
 if(!await crypto.subtle.verify(sign,tlsPub,await crypto.subtle.sign(sign,tlsKey,proof),proof))throw Error('TLS key mismatch.');
 let at=meta.offset+32;
 for(const [key,len] of Object.entries(meta.fields)){
  const str=['SSID','PASS','dashAuth','dashCert','dashKey'].includes(key);
  const data=str?bytes(pair[key]):unhex(pair[key]);
  if((str?data.length>=len:data.length!==len)||app.subarray(at,at+len).some(Boolean))throw Error('Invalid '+key+' field.');
  app.set(data,at);at+=len;
 }
 let pos=24,sum=239,found=false;
 const dv=new DataView(app.buffer,app.byteOffset,app.length);
 for(let i=0;i<app[1];i++){
  const n=dv.getUint32(pos+4,true);pos+=8;
  if(pos<=meta.offset&&at<=pos+n)found=true;
  if(pos+n>app.length)throw Error('Invalid segment.');
  for(const b of app.subarray(pos,pos+n))sum^=b;
  pos+=n;
 }
 const check=pos|15;
 if(!found||check+33!==app.length)throw Error('Incompatible image layout.');
 app[check]=sum;app.set(unhex(await sha(app.subarray(0,check+1))),check+1);
 const update=new Uint8Array(108+app.length),header=new DataView(update.buffer);
 update.set(bytes(meta.magic));header.setUint32(4,meta.version,true);header.setUint32(8,app.length,true);
 update.set(unhex(await sha(app)),12);
 if(legacy){
  const privateKey=await crypto.subtle.importKey('pkcs8',der(pair.signing),ec,false,['sign']);
  const pub=await crypto.subtle.importKey('raw',unhex(pair.updateKey),ec,false,['verify']);
  const sig=await crypto.subtle.sign(sign,privateKey,update.subarray(0,44));
  if(!await crypto.subtle.verify(sign,pub,sig,update.subarray(0,44)))throw Error('Legacy key mismatch.');
  update.set(new Uint8Array(sig),44);
 }else{
  const key=await crypto.subtle.importKey('raw',unhex(pair.authKey),{name:'HMAC',hash:'SHA-256'},false,['sign']);
  const data=new Uint8Array([79,84,65,2,...update.subarray(0,44)]);
  update.set(new Uint8Array(await crypto.subtle.sign('HMAC',key,data)),44);
  update.set(bytes('RP2'),76);
 }
 update.set(app,108);
 return {factory,update};
}
