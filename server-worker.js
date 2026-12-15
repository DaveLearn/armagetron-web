// Runs the dedicated server in a Web Worker for the player hosting a game.
//
// Messages in:
//   {type: 'start', build, data: ArrayBuffer, config: text}
//       data is gamedata.bin; config goes into autoexec.cfg
//   {type: 'command', text}        a server console command
//   {type: 'packet', from, data}   a game packet for the server
// Messages out:
//   {type: 'packet', to, data}     a packet the server sends
//   {type: 'log', text} / {type: 'started'} / {type: 'error', text}
'use strict';
let Module = null;
const log = (text) => postMessage({ type: 'log', text });

async function start({ build, data, config }) {
  const v = `?v=${build}`;
  importScripts('gamedata.js' + v, 'armagetron-server.js' + v);
  Module = await createArmagetronServer({ print: log, printErr: log, thisProgram: '/usr/local/bin/armagetronad-dedicated', locateFile: (p) => p + v });
  Module.qznet = {
    inbox: [], wake: null,
    localAddr: '10.0.0.1:4534',
    send: (to, packet) => postMessage({ type: 'packet', to, data: packet }, [packet.buffer]),
  };
  Module.aaCommands = [];
  installGameData(Module.FS, data);
  Module.FS.mkdirTree('/armagetron-user/var');
  Module.FS.writeFile('/armagetron-user/var/autoexec.cfg', config);
  postMessage({ type: 'started' });
  Module.callMain([]);
}

onmessage = ({ data: msg }) => {
  if (msg.type === 'start') start(msg).catch((e) => postMessage({ type: 'error', text: String(e && e.stack || e) }));
  else if (!Module || !Module.qznet) return;
  else if (msg.type === 'packet') {
    Module.qznet.inbox.push({ from: msg.from, data: msg.data });
    if (Module.qznet.wake) Module.qznet.wake();
  } else if (msg.type === 'command') {
    Module.aaCommands.push(msg.text);
    if (Module.qznet.wake) Module.qznet.wake();   // it checks for commands before each wait
  }
};
