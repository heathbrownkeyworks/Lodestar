// Shared color hex clipboard bridge for RaceMenu ColorPicker instances.
// Uses the plugin's Win32 clipboard (`copy|<hex>` / `pasteColor`) with an in-memory fallback
// so copy/paste also works in the browser harness without native clipboard support.
let activeGame = null;
let offPaste = null;
let memory = '';
let pendingPaste = null;

export function bindColorClipboard(game) {
  offPaste?.();
  activeGame = game;
  offPaste = game?.on?.('pastedColor', (text) => {
    const value = typeof text === 'string' && text.trim() ? text : memory;
    const handler = pendingPaste;
    pendingPaste = null;
    handler?.(value);
  }) ?? null;
  return () => {
    offPaste?.();
    offPaste = null;
    if (activeGame === game) activeGame = null;
    pendingPaste = null;
  };
}

export function copyColorHex(hex) {
  const value = String(hex ?? '').trim();
  if (!value) return;
  memory = value;
  try {
    navigator?.clipboard?.writeText?.(value)?.catch?.(() => {});
  } catch {
    // Ultralight or headless contexts may not expose navigator.clipboard.
  }
  activeGame?.send?.(`copy|${value}`);
}

export function requestColorPaste(onText) {
  if (typeof onText !== 'function') return;
  if (activeGame?.send) {
    pendingPaste = onText;
    activeGame.send('pasteColor');
    // Fallback for harnesses/hosts that do not respond with `pastedColor`.
    setTimeout(() => {
      if (pendingPaste === onText) {
        pendingPaste = null;
        if (memory) {
          onText(memory);
          return;
        }
        try {
          navigator?.clipboard?.readText?.().then((text) => onText(text || '')).catch(() => {});
        } catch {
          // Ignore unavailable browser clipboard.
        }
      }
    }, 80);
    return;
  }
  onText(memory);
}
