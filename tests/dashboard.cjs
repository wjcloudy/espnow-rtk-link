const fs = require('node:fs')
const vm = require('node:vm')
const assert = require('node:assert/strict')
const read = name => fs.readFileSync(name,'utf8')
new vm.Script(read('web/setup.js'),{filename:'web/setup.js'})
const page = read('web/rtk.html')
new vm.Script(read('web/shell.js'),{filename:'web/shell.js'})
for (const match of read('clients/android/usb.html').matchAll(/<script>([\s\S]*?)<\/script>/g))
  new vm.Script(match[1],{filename:'clients/android/usb.html'})
for (const name of ['web/rtk.html','src/dashboard.h']) {
  const scripts = [...read(name).matchAll(/<script>([\s\S]*?)<\/script>/g)]
  assert(scripts.length)
  for (const match of scripts) new vm.Script(match[1],{filename:name})
}
for (const file of fs.readdirSync('clients/android/assets').filter(n=>n.endsWith('.js'))) {
  new vm.Script(read('clients/android/assets/'+file),{filename:file})
}

// Exercise the real diagram against only the elements present in the template.
const nodes = new Map([...page.matchAll(/id="(r\w+)"/g)].map(([,id])=>{
  const title = {}
  return [id,{dataset:{},title,querySelector:()=>title}]
}))
const document = {getElementById(id){assert(nodes.has(id),id);return nodes.get(id)}}
const source = page.slice(page.indexOf('const get=id=>'),page.indexOf('const utf8='))
const diagram = vm.runInNewContext(source+'\ndiagram',{document})
const snapshot = {paired:1,enc:1,mode:'lr250',baseNative:1,baseUsb:2,roverUsb:1,baseRx:4,roverTx:5,baud:9600}
diagram(snapshot)
assert.equal(nodes.get('rBaseSerial').textContent,'USB serial · CDC')
assert.equal(nodes.get('rRoverSerial').textContent,'Serial · 115200')
assert.equal(nodes.get('rBasePin').textContent,'UART · RX4')
assert.equal(nodes.get('rRoverPin').textContent,'UART · TX5')
assert.equal(nodes.get('rBaseNet').title.textContent,'USB Ethernet · Base')
assert.equal(nodes.get('rBaseNet').dataset.on,'1')
assert.equal(nodes.get('rRoverNet').dataset.on,'0')
diagram({paired:0,roverAP:1,roverClients:1})
assert.equal(nodes.get('rRoverNet').title.textContent,'Wi-Fi · Rover')
assert.equal(nodes.get('rBaseCount').textContent,'Unknown')
assert.equal(nodes.get('rRoverCount').textContent,'1 client')
