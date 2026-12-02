// node tools/cia_banner.mjs <acww.bnr>: bannertool's banner with its model stored, not packed, in place (`make cia`),
// so that the web builder can write the ROM's title logo into the .cia's banner (web/js/banner.mjs).
import { readFileSync, writeFileSync } from "node:fs";
import { storedBanner } from "../web/js/banner.mjs";

const [bnr] = process.argv.slice(2);
writeFileSync(bnr, storedBanner(new Uint8Array(readFileSync(bnr))));
