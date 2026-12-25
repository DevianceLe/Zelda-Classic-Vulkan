// The list of pages on a narrow screen, and links that lead into a closed question.
// Everything else works without scripts.
(function () {
  function reveal() {
    var d = location.hash && document.getElementById(decodeURIComponent(location.hash.slice(1)));
    if (d && d.tagName === 'DETAILS') { d.open = true; d.scrollIntoView(); }
  }
  window.addEventListener('hashchange', reveal);
  reveal();
  var b = document.getElementById('pages'), s = document.getElementById('side');
  if (!b || !s) return;
  b.addEventListener('click', function () {
    var open = s.classList.toggle('open');
    b.setAttribute('aria-expanded', open);
    b.textContent = open ? 'Close' : 'All pages';
    if (open) window.scrollTo(0, 0);
  });
})();
