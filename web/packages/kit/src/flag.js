// A Boolean whose control is on unless told otherwise (a panel's lift, a dialog's open) cannot be turned off by
// presence alone, so its attribute also takes "false": lift="false" is off, lift or lift="" or any other value is
// on, and no attribute at all leaves the inner component's own default. Such props are declared type 'String' in
// the wrapper, so Svelte hands over the attribute's text (or a property's true or false) as it is, and the
// wrapper passes flag(value) on.
export function flag(value) {
  if (value === undefined || value === null) return undefined;
  return value !== false && value !== 'false';
}
