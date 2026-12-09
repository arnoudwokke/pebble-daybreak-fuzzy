'use strict';

// The settings page's look, injected by index.js's customFn over Clay's own
// styles: a plain list in the phone's font. Colours are per-theme palettes of
// role-named custom properties, selected by body[data-theme] (the
// SETTINGS_THEME value; Ink is also the fallback). The accent is the theme's
// mark on the face. index.js sets the sky roles from the ring's colours.
module.exports = [
  // Ink
  'body,body[data-theme="1"]{' +
      '--bg:#000000;--line:#555555;--text:#FFFFFF;--muted:#AAAAAA;--accent:#FFFF55;' +
      '--on-accent:#000000;--well:#808080}',
  // Paper
  'body[data-theme="2"]{' +
      '--bg:#FFFFFF;--line:#AAAAAA;--text:#000000;--muted:#555555;--accent:#AA0000;' +
      '--on-accent:#FFFFFF;--well:#808080}',
  'html,body{margin:0;padding:0;background:var(--bg);color:var(--text);' +
      'font:16px/1.35 Roboto,system-ui,sans-serif}',
  '*{transition:none!important;border-radius:0!important}',
  '#main-form{padding:0 0 calc(72px + env(safe-area-inset-bottom,0px))}',
  '.db-head{padding:22px 16px 0}',
  '.db-head h1{margin:0;font:700 26px/1 Roboto,system-ui,sans-serif;text-transform:none;color:var(--text)}',
  '.db-head small{display:block;font:400 14px/1.4 Roboto,system-ui,sans-serif;color:var(--muted);margin-top:4px}',
  '.db-sky{height:4px;margin:14px 0 0;background:linear-gradient(90deg,' +
      'var(--sky-night) 0 30%,var(--sky-dawn) 30% 33%,var(--sky-day) 33% 67%,' +
      'var(--sky-dusk) 67% 70%,var(--sky-night) 70%)}',
  '.section{background:none;border:0;box-shadow:none;margin:8px 0 0;padding:0}',
  '.section>.component{padding:0 16px;margin:0;background:none}',
  '.section>.component:after{display:none!important}',
  '.section>.component-heading{background:none!important;padding:20px 16px 4px}',
  '.section h4{margin:0;font:700 14px/1 Roboto,system-ui,sans-serif;text-transform:none;' +
      'letter-spacing:.02em;color:var(--accent)}',
  '.component-select,.component-input{border-bottom:1px solid var(--line)}',
  '.component-select label{display:flex;align-items:center;justify-content:space-between;gap:12px;' +
      'padding:14px 0;position:relative;min-height:0}',
  '.component-select .label{flex:none;padding:0;font-size:16px;color:var(--text)}',
  '.component-select .value{position:static;min-width:0;padding:0 22px 0 0;background:none;' +
      'font-size:15px;color:var(--muted);text-align:right;white-space:nowrap;overflow:hidden;' +
      'text-overflow:ellipsis}',
  '.component-select .value:after{content:"";position:absolute;right:4px;top:50%;margin-top:-5px;' +
      'width:7px;height:7px;border:solid var(--muted);border-width:2px 2px 0 0;' +
      'transform:rotate(45deg);background:none}',
  '.component-select select{position:absolute;inset:0;width:100%;height:100%;opacity:0}',
  '.component-color{border-bottom:1px solid var(--line)}',
  '.component-color label{display:flex;align-items:center;justify-content:space-between;gap:12px;' +
      'padding:12px 0;min-height:0}',
  '.component-color .label{flex:none;padding:0;font-size:16px;color:var(--text)}',
  '.component-color .value{width:44px;height:24px;margin:0;border:1px solid var(--line);' +
      'box-shadow:none}',
  '.component-color .picker-wrap .picker{background:var(--well);box-shadow:none}',
  '.component-color .color-box-wrap .color-box-container .color-box.selected{transform:none;' +
      'box-shadow:inset 0 0 0 2px var(--well),inset 0 0 0 4px var(--text)}',
  // Each window's place on the face, three on top and three at the bottom,
  // to the left of its reading and its label.
  '.section>.db-slot,.section>.db-title{position:relative;padding-left:66px}',
  '.db-slot:has(+.db-title:not(.hide)){border-bottom:0}',
  '.db-pos{position:absolute;left:16px;top:50%;margin-top:-20px;display:grid;' +
      'grid-template-columns:repeat(3,8px);grid-template-rows:8px 10px 8px;gap:2px;padding:3px;' +
      'border:2px solid var(--line)}',
  '.db-slot:has(+.db-title:not(.hide))>.db-pos{top:100%}',
  '.db-pos i{background:var(--line);opacity:.6}',
  '.db-pos i.on{background:var(--accent);opacity:1}',
  '.db-pos i.mid{grid-column:1/-1;background:none}',
  '.component-input label{display:flex;align-items:center;justify-content:space-between;gap:12px;' +
      'padding:10px 0 14px}',
  '.component-input .label{flex:none;padding:0;font-size:15px;color:var(--muted)}',
  '.component-input .input{flex:1;min-width:0;margin:0}',
  '.component-input input{min-height:0;padding:4px 0;border:0;border-bottom:2px solid var(--line);' +
      'background:none;color:var(--text);font:15px Roboto,system-ui,sans-serif;text-align:right}',
  '.component-input input:focus{outline:0;border-bottom-color:var(--accent)}',
  '.component-input input::placeholder{color:var(--muted);opacity:.7}',
  '.db-bar{position:fixed;left:0;right:0;bottom:0;display:flex;gap:4px;' +
      'padding:10px 12px calc(10px + env(safe-area-inset-bottom,0px));background:var(--bg);' +
      'border-top:1px solid var(--line)}',
  '.db-bar .component{position:static;margin:0;padding:0;background:none}',
  '.db-bar .component:before,.db-bar .component:after{display:none!important}',
  '.db-bar button{min-width:0;margin:0;padding:13px 14px;border:0;background:none;color:var(--text);' +
      'box-shadow:none;font:500 15px/1 Roboto,system-ui,sans-serif;text-transform:none}',
  '.db-bar .component-submit{margin-left:auto}',
  '.db-bar .component-submit button{padding:13px 30px;background:var(--accent);color:var(--on-accent)}',
].join('\n');
