import {createPair,assemble} from './core.js';
import fs from 'node:fs';
import assert from 'node:assert/strict';
import {X509Certificate,createPublicKey,verify} from 'node:crypto';
const folder=process.argv[2]||'site';
for(const file of fs.readdirSync(folder).filter(f=>f.endsWith('.json')&&f!=='index.json')){
 const meta=JSON.parse(fs.readFileSync(folder+'/'+file));
 const pair=await createPair(meta.target,'02:00:00:00:51:01','02:00:00:00:51:02');
 const cert=new X509Certificate(pair.dashCert);
 assert(cert.checkIP('192.168.4.1')&&cert.checkIP('192.168.5.1')&&cert.verify(cert.publicKey));
 const raw=fs.readFileSync(folder+'/'+meta.target+'.template.bin');
 const {factory,update}=await assemble(pair,meta,raw);
 assert(verify('sha256',update.slice(0,44),{key:createPublicKey(pair.signing),dsaEncoding:'ieee-p1363'},update.slice(44,108)));
 assert.deepEqual(factory.slice(65536),update.slice(108));
 await assert.rejects(assemble({...pair,ROVER:pair.MASTER},meta,raw));
 raw[65580]^=1;await assert.rejects(assemble(pair,meta,raw));
 console.log(meta.target,'identity, certificate, update signature, digest and rejection tests passed');
}
