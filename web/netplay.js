// Peer-to-peer multiplayer for a game engine compiled to WebAssembly.
//
// Nothing here knows which game it is: it is the packet routing and invite
// link code from qz-web (https://github.com/DaveLearn/qz-web), pulled out so
// another port can use it.
//
// The engine can't use UDP in a browser, so each engine instance gets a
// Module.qznet bridge (see port/net_web.cpp): packets out go to
// qznet.send(addr, data) and packets in are pushed onto qznet.inbox.
// Addresses are virtual:
//
//   10.0.0.1:<port>   the server, in a Web Worker on the host's page
//   10.0.0.2:<port>   the host's own client
//   10.0.1.N:<port>   remote players, one per WebRTC data channel
//
// On the host page, HostRouter connects the host's client, the server Worker
// and every remote player's channel. On a guest page, guestLink sends
// everything the client sends over the channel to the host, and delivers
// what comes back as if from the server.
'use strict';

const netplay = (() => {
  const PORT = 4534;
  const SERVER_ADDR = `10.0.0.1:${PORT}`, HOST_CLIENT_ADDR = `10.0.0.2:${PORT}`;

  function attach(Module, localAddr, send) {
    Module.qznet = { inbox: [], localAddr, send, wake: null };
    return Module.qznet;
  }
  // Queue a packet and end the engine's wait, if it is waiting for one.
  function deliver(net, from, data) {
    net.inbox.push({ from, data });
    if (net.wake) net.wake();
  }

  class HostRouter {
    constructor(worker, clientModule) {
      this.worker = worker;
      this.peers = new Map();   // virtual address -> RTCDataChannel
      this.nextGuest = 1;
      this.client = attach(clientModule, HOST_CLIENT_ADDR, (to, data) => this.toServer(HOST_CLIENT_ADDR, data));
      worker.addEventListener('message', (e) => {
        if (e.data.type === 'packet') this.fromServer(e.data.to, e.data.data);
      });
    }
    toServer(from, data) { this.worker.postMessage({ type: 'packet', from, data }, [data.buffer]); }
    fromServer(to, data) {
      if (to === HOST_CLIENT_ADDR) { deliver(this.client, SERVER_ADDR, data); return; }
      const ch = this.peers.get(to);
      if (ch && ch.readyState === 'open') ch.send(data);
    }
    // Returns the virtual address the server will see this player as.
    addPeer(channel) {
      const addr = `10.0.1.${this.nextGuest++}:${PORT}`;
      channel.binaryType = 'arraybuffer';
      this.peers.set(addr, channel);
      channel.addEventListener('message', (e) => this.toServer(addr, new Uint8Array(e.data)));
      return addr;
    }
    removePeer(addr) { this.peers.delete(addr); }
  }

  function guestLink(clientModule, channel) {
    channel.binaryType = 'arraybuffer';
    const net = attach(clientModule, `10.0.1.0:${PORT}`, (to, data) => { if (channel.readyState === 'open') channel.send(data); });
    channel.addEventListener('message', (e) => deliver(net, SERVER_ADDR, new Uint8Array(e.data)));
    return net;
  }

  // ---- Invite links. Each guest gets a data channel to the host that
  // behaves like UDP (unordered, no retransmits) for game packets.
  const GAME_CHANNEL_ID = 1000;   // negotiated id

  // p2p.js finds the other players and connects to them.
  const p2p = (opts) => import(`./p2p.js?v=${opts.build}`);
  const room = ({ appId, via, lan, log }) => ({ app: appId, via, lan, log });
  // connect() with a retry() that works from the start
  function finding(opts, code, handlers) {
    let found = null;
    const p = p2p(opts).then((m) => (found = m.connect(code, room(opts), { onStatus: opts.onStatus, ...handlers })));
    p.retry = () => { if (found) found.retry(); };
    return p;
  }

  const openGameChannel = (pc) => pc.createDataChannel('game', { negotiated: true, id: GAME_CHANNEL_ID, ordered: false, maxRetransmits: 0 });

  // Host: opens a room and hands each player who arrives to the router.
  // Resolves with the URL parameters a guest needs.
  // opts: appId, build, via ('nostr' or 'torrent', or else both), lan (no STUN), log
  async function host(router, opts) {
    const addrs = new Map();
    const leave = (id) => {
      const addr = addrs.get(id);
      if (!addr) return;
      addrs.delete(id);
      router.removePeer(addr);
      opts.log(`[net] player ${id} left`);
      if (opts.onLeave) opts.onLeave(addr);
    };
    const code = await (await p2p(opts)).host(room(opts), {
      onLeave: leave,
      onGuest: (id, pc) => {
        const ch = openGameChannel(pc);
        const add = () => { if (!addrs.has(id)) { addrs.set(id, router.addPeer(ch)); opts.log(`[net] player ${id} is ${addrs.get(id)}`); } };
        if (ch.readyState === 'open') add(); else ch.onopen = add;
        ch.onclose = () => leave(id);   // they closed the page
      },
    });
    return { join: code };
  }

  // Guest: resolves with the open game channel to the host. Has retry().
  // opts.onStatus(text) says how the search for the host is going.
  function connect(code, opts) {
    const found = finding(opts, code, { setup: (pc) => {
      const ch = openGameChannel(pc);
      // Otherwise the host only notices after a timeout.
      addEventListener('pagehide', () => { ch.close(); pc.close(); });
      return ch;
    } });
    const open = found.then((ch) => new Promise((ok) => { if (ch.readyState === 'open') ok(ch); else ch.onopen = () => ok(ch); }));
    return Object.assign(open, { retry: found.retry });
  }

  return { SERVER_ADDR, HostRouter, guestLink, host, connect };
})();
