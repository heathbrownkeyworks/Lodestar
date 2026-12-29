// Enter or Space on one of an element's own buttons, while it has real focus (Tab, Magelight's pad), presses it
// once and is kept from the page. Some browsers also click a button on the key-up of Space, so that is stopped
// too, or one press would act twice. find(event) names the button the key is on, or nothing when the key is not
// this element's. Called in a wrapper's $effect, whose cleanup it returns.
export function pressKeys(host, find) {
  const down = (event) => {
    if (event.key !== 'Enter' && event.key !== ' ') return;
    const button = find(event);
    if (!button) return;
    event.preventDefault();
    event.stopPropagation();
    if (!event.repeat) button.click();
  };
  const up = (event) => {
    if (event.key === ' ' && find(event)) event.preventDefault();
  };
  host.addEventListener('keydown', down);
  host.addEventListener('keyup', up);
  return () => {
    host.removeEventListener('keydown', down);
    host.removeEventListener('keyup', up);
  };
}
