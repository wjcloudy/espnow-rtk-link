// Used by the hosted installer and the offline S3 page. No network access.
export async function packageImage(pair,meta,app,verifyIdentity){
 const bytes=s=>new TextEncoder().encode(s);
 const sha=async a=>new Uint8Array(await crypto.subtle.digest('SHA-256',a));
 const unhex=s=>{
  const raw=s.replaceAll(':','');
  if(!/^(?:[0-9a-f]{2})+$/i.test(raw))throw Error('Invalid pair data.');
  return Uint8Array.from(raw.match(/../g),v=>parseInt(v,16));
 };
 let at=meta.offset+32;
 for(const [key,len] of Object.entries(meta.fields)){
  const str=['SSID','PASS','dashAuth','dashCert','dashKey'].includes(key);
  const data=str?bytes(pair[key]):unhex(pair[key]);
  if((str?data.length>=len:data.length!==len)||app.subarray(at,at+len).some(Boolean))throw Error('Invalid '+key+' field.');
  app.set(data,at);at+=len;
 }
 if(verifyIdentity)await verifyIdentity(app.subarray(meta.offset,at));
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
 app[check]=sum;app.set(await sha(app.subarray(0,check+1)),check+1);
 const update=new Uint8Array(108+app.length),header=new DataView(update.buffer);
 update.set(bytes(meta.magic));header.setUint32(4,meta.version,true);header.setUint32(8,app.length,true);
 update.set(await sha(app),12);

 const key=await crypto.subtle.importKey('raw',unhex(pair.authKey),{name:'HMAC',hash:'SHA-256'},false,['sign']);
 const data=new Uint8Array([79,84,65,2,...update.subarray(0,44)]);
 update.set(new Uint8Array(await crypto.subtle.sign('HMAC',key,data)),44);
 update.set(bytes('RP2'),76);
 update.set(app,108);
 return update;
}
