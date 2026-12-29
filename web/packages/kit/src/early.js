// A page may set an element's property before the kit has defined its tag: the value then sits on the element
// itself and hides the kit's own property of that name. This runs before the first draw and sends each such value
// back through the kit's setter, so it is read as the page's word and coerced as an attribute would be, and a
// property set by script wins over the attribute in the markup, as on the browser's own elements. It uses only
// what the browser shows: an own key with a setter further up the prototype chain. Every wrapper names it in its
// options: extend: early.
function hasSetter(object, key) {
  for (let at = Object.getPrototypeOf(object); at; at = Object.getPrototypeOf(at)) {
    const found = Object.getOwnPropertyDescriptor(at, key);
    if (found) return !!found.set;
  }
  return false;
}

export function early(Element) {
  return class extends Element {
    connectedCallback() {
      for (const key of Object.keys(this)) {
        if (!hasSetter(this, key)) continue;
        const value = this[key];
        delete this[key];
        this[key] = value;
      }
      return super.connectedCallback();
    }
  };
}
