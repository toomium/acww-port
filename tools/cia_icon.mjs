// node tools/cia_icon.mjs <acww.cia> <rom.nds>: the .cia's icon and banner replaced by the ROM's icon and title logo, in
// place (`make cia ROM=...`). The result has game content in it: for your own console, not for a release.
import { readFileSync, writeFileSync } from "node:fs";
import { ciaFromRom } from "../web/js/cia.mjs";

const [cia, rom] = process.argv.slice(2);
writeFileSync(cia, await ciaFromRom(new Uint8Array(readFileSync(cia)), new Uint8Array(readFileSync(rom))));
