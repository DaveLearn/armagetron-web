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

  // ---- Invite links. Trystero passes the WebRTC connection details over
  // public Nostr relays or BitTorrent trackers, encrypted with the room
  // code. Each guest then gets a data channel to the host that behaves like
  // UDP (unordered, no retransmits) for game packets.
  const GAME_CHANNEL_ID = 1000;   // negotiated id; Trystero's own channel is auto-numbered

  function newRoomCode() {
    const abc = '23456789abcdefghjkmnpqrstuvwxyz';
    const r = crypto.getRandomValues(new Uint8Array(12));
    return [0, 4, 8].map((i) => Array.from(r.slice(i, i + 4), (b) => abc[b % abc.length]).join('')).join('-');
  }

  // opts: appId, via ('torrent' or the default 'nostr'), lan (no STUN), log
  async function joinRoom(code, opts) {
    const trystero = await import('./vendor/trystero-0.27.0.mjs');
    const config = { appId: opts.appId, password: code };
    if (opts.lan) config.rtcConfig = { iceServers: [] };
    const room = trystero[opts.via === 'torrent' ? 'torrent' : 'nostr'].joinRoom(config, code);
    room.onError((e) => opts.log(`[net] ${e.code || ''} ${e.message || e}`));
    return room;
  }
  function openGameChannel(room, peerId) {
    const peer = room.getPeers()[peerId];
    return peer && peer.connection
      ? peer.connection.createDataChannel('game', { negotiated: true, id: GAME_CHANNEL_ID, ordered: false, maxRetransmits: 0 }) : null;
  }

  // Host: opens a room and hands each player who arrives to the router.
  // Resolves with the URL parameters a guest needs.
  async function host(router, opts) {
    const code = newRoomCode();
    const room = await joinRoom(code, opts);
    const self = await room.getSelf();
    const addrs = new Map();
    const leave = (peerId) => {
      const addr = addrs.get(peerId);
      if (!addr) return;
      addrs.delete(peerId);
      router.removePeer(addr);
      opts.log(`[net] player ${peerId.slice(0, 6)} left`);
      if (opts.onLeave) opts.onLeave(addr);
    };
    room.onPeerJoin(({ peerId }) => {
      const ch = openGameChannel(room, peerId);
      if (!ch) { opts.log(`[net] no direct connection to ${peerId.slice(0, 6)}`); return; }
      ch.onopen = () => { addrs.set(peerId, router.addPeer(ch)); opts.log(`[net] player ${peerId.slice(0, 6)} connected as ${addrs.get(peerId)}`); };
      ch.onclose = () => leave(peerId);   // they closed the page
    });
    room.onPeerLeave(({ peerId }) => leave(peerId));   // or the connection was lost
    return { join: code, h: self.peerId };
  }

  // Guest: resolves with the open game channel to the host.
  async function connect(code, hostId, opts) {
    const room = await joinRoom(code, opts);
    return new Promise((resolve) => {
      room.onPeerJoin(({ peerId }) => {
        if (peerId !== hostId) return;   // other guests: not needed
        const ch = openGameChannel(room, peerId);
        if (!ch) { opts.log('[net] could not connect directly to the host'); return; }
        const pc = room.getPeers()[peerId].connection;
        ch.onopen = () => { opts.log('[net] connected to host'); resolve(ch); };
        // Otherwise the host only notices after a timeout.
        addEventListener('pagehide', () => { ch.close(); pc.close(); });
      });
      room.onPeerLeave(({ peerId }) => { if (peerId === hostId) opts.log('[net] host left'); });
    });
  }

  return { SERVER_ADDR, HostRouter, guestLink, host, connect };
})();
