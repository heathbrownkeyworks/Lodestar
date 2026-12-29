// After the build: the painted art the kit's controls draw goes beside the kit, under icons/, where the
// elements look for it. Only the corner (Panel and Dialog) for now; each control that draws more adds its
// files here. The whole of Lodestar's art goes into a folder of its own, for a page that shows any of it
// (a row's art, say) to copy what it uses from.
import { cpSync, mkdirSync, rmSync } from 'node:fs';

const shared = new URL('../../../../data/Magelight/Lodestar/shared/icons/', import.meta.url);
const fonts = new URL('../../../../data/Magelight/Lodestar/shared/fonts/', import.meta.url);
const kit = new URL('../dist/lodestar-kit/icons/', import.meta.url);
const art = new URL('../dist/lodestar-kit-art/icons/', import.meta.url);

mkdirSync(kit, { recursive: true });
for (const name of ['corner.png']) cpSync(new URL(name, shared), new URL(name, kit));

// Jost is inlined in the kit's stylesheet, so its licence goes beside it.
cpSync(new URL('OFL-1.1.txt', fonts), new URL('../dist/lodestar-kit/OFL-1.1.txt', import.meta.url));

rmSync(art, { recursive: true, force: true });
cpSync(shared, art, { recursive: true });
