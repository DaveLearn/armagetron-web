// Unpacks gamedata.bin (see stage.py) into an engine's virtual filesystem:
// a 4 byte length, that much JSON [[path, size], ...], then the files.
'use strict';
function installGameData(FS, buffer) {
  const n = new DataView(buffer).getUint32(0, true);
  const index = JSON.parse(new TextDecoder().decode(new Uint8Array(buffer, 4, n)));
  let at = 4 + n;
  for (const [path, size] of index) {
    FS.mkdirTree(path.slice(0, path.lastIndexOf('/')));
    FS.writeFile(path, new Uint8Array(buffer, at, size));
    at += size;
  }
}
