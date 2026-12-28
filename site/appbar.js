// Shared by the app and standalone reference pages. Wrapped navigation and
// late font loading must reserve the same fixed-header space on every page.
if (typeof document !== 'undefined') {
  const header = document.querySelector('.site-header');
  if (header) {
    const measure = () => {
      const height = header.getBoundingClientRect().height;
      if (height) document.documentElement.style.setProperty('--appbar-height', `${height}px`);
    };
    measure();
    if (typeof ResizeObserver !== 'undefined') new ResizeObserver(measure).observe(header);
    else window.addEventListener('resize', measure);
  }
}
