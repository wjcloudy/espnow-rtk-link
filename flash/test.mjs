import {createPair,createRover,assemble,checkPair} from './core.js';
import fs from 'node:fs';
import assert from 'node:assert/strict';
import {X509Certificate,createHmac} from 'node:crypto';
const folder=process.argv[2]||'site';
for(const file of fs.readdirSync(folder).filter(f=>f.endsWith('.json')&&f!=='index.json')){
 const meta=JSON.parse(fs.readFileSync(folder+'/'+file));
 const pair=await createPair(meta.target,'02:00:00:00:51:01','02:00:00:00:51:02');
 assert.equal(pair.PASS,"RangePair-Setup");
 const cert=new X509Certificate(pair.dashCert);
 assert(cert.checkIP('192.168.4.1')&&cert.checkIP('192.168.5.1')&&cert.verify(cert.publicKey));
 const raw=fs.readFileSync(folder+'/'+meta.target+'.template.bin');
 if(meta.target==='s3-n16r8'){
  for(const slot of [2,3,4]){
   const mac='02:00:00:00:51:0'+(slot+1);
   const a=await createRover(pair,mac,slot);
   assert.equal(a.MASTER,pair.MASTER);assert.notEqual(a.authKey,pair.authKey);
   const derive=label=>createHmac('sha256',Buffer.from(pair.authKey,'hex')).update('RangePair/'+label+'/'+slot+'/'+mac.replaceAll(':','')).digest('hex');
   assert.equal(a.authKey,derive('auth'));assert.equal(a.LMK,derive('lmk').slice(0,32));
   assert(new X509Certificate(a.dashCert).checkIP('192.168.'+(slot+4)+'.1'));
   assert.throws(()=>checkPair({...a,slot:undefined}));
   assert.throws(()=>checkPair({...a,slot:slot===4?2:4}));
   assert.throws(()=>checkPair({...pair,slot}));
   const image=await assemble(a,meta,raw);
   assert(Buffer.from(image.factory).includes(Buffer.from('RangePair-R'+slot+'-')));
   await assert.rejects(createRover(a,pair.ROVER,2));
  }
  await assert.rejects(createRover(pair,pair.ROVER,2));
 }
 const {factory,update}=await assemble(pair,meta,raw);
 assert(update.length-108<=(meta.target==='s3-n16r8'?0x640000:meta.target==='s3'?0x330000:0x140000));
 assert(!pair.signing);
 const mac=createHmac('sha256',Buffer.from(pair.authKey,'hex')).update(Buffer.from([79,84,65,2])).update(update.slice(0,44)).digest();
 assert(mac.equals(update.slice(44,76)));
 assert.equal(Buffer.from(update.slice(76,79)).toString(),'RP2');
 await assert.rejects(assemble(pair,meta,raw,true));
 assert.deepEqual(factory.slice(65536),update.slice(108));
 await assert.rejects(assemble({...pair,ROVER:pair.MASTER},meta,raw));
 raw[65580]^=1;await assert.rejects(assemble(pair,meta,raw));
 console.log(meta.target,'identity, certificate, pair authentication, digest and rejection tests passed');
}
