// Where the painted art lives, relative to the page. Lodestar's own views sit two folders below the
// mod's shared folder, so that is the default. A page in another folder (a mod using the kit) calls
// setArtBase once, before it draws anything, with the way to the same folder from where it is.
let base = '../../shared/';

export function artBase() {
  return base;
}

export function setArtBase(next) {
  base = next.endsWith('/') ? next : next + '/';
}

// A character's portrait, as the plugin names it ('Lodestar/portraits/<name>.png', from Data\Magelight), from
// where the page is: the mod's folder is the one that holds the shared folder. '' for none, and for a file
// outside the mod's folder, which the plugin never gives.
export function portraitUrl(file) {
  const own = 'Lodestar/';
  if (!file || !file.startsWith(own)) return '';
  return base.replace(/shared\/$/, '') + file.slice(own.length);
}
