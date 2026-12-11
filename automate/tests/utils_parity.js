/*
Copyright (c) 2022-2026 DataReel Software Development

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version, with the additional terms in the
NOTICE file.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program. If not, see <https://www.gnu.org/licenses/>.

NOT FINANCIAL ADVICE: for data analysis only; see NOTICE.
*/
// SPDX-License-Identifier: GPL-3.0-or-later
// utils_parity.js OTT_UTILS: proves `ott-utils` gives the same answers as the OSA site's calculators.
//
// It loads the site's own code (fixtures/osa_utils.js, a copy of the websites repo's
// datareel/ocacore/stocks/utils/osa_utils.js) with a small stand-in for the browser page, fills each calculator's
// form with a case, and turns the HTML the site writes into the tab-separated lines `ott-utils NAME --tsv` prints
// (label TAB value, table rows, "note TAB ...", "none" for the site's hint). Every case must match byte for byte.
// The cases are hand-picked edge cases (rounding ties, -0, grouping, junk in the inputs, missing inputs) and
// 400 seeded random ones per calculator. Rows OTT adds ("extra TAB ...") are not compared.
'use strict';
const fs = require('fs');
const path = require('path');
const { execFileSync } = require('child_process');

const ottUtils = process.argv[2];
if (!ottUtils) { console.error('usage: node utils_parity.js OTT_UTILS'); process.exit(2); }

// ---- the site's code in a stand-in page ----
let ready = null;
const outputs = {};
let forms = [];
global.document = {
  addEventListener: (type, fn) => { if (type === 'DOMContentLoaded') ready = fn; },
  getElementById: (id) => { if (!outputs[id]) outputs[id] = { innerHTML: '' }; return outputs[id]; },
  querySelectorAll: () => forms,
};
eval(fs.readFileSync(path.join(__dirname, 'fixtures', 'osa_utils.js'), 'utf8'));
if (!ready) { console.error('osa_utils.js registered no DOMContentLoaded handler'); process.exit(2); }

const CALCS = {
  'average-down': { util: 'average_down', out: 'osa-avgdown-out', fields: ['held', 'avg', 'add', 'price', 'target'] },
  'price-targets': { util: 'price_targets', out: 'osa-targets-out', fields: ['price', 'shares', 'tp', 'sl'] },
  'dt-targets': { util: 'day_trade_targets', out: 'osa-dt-out', fields: ['price'] },
  'percent-change': { util: 'percent_change', out: 'osa-pct-out', fields: ['start', 'end'] },
  'pl-return': { util: 'pl_return', out: 'osa-pl-out', fields: ['buy', 'shares', 'sell'] },
};

function text(html) {
  return html.replace(/<[^>]+>/g, '').replace(/ &mdash; /g, ' - ').replace(/&mdash;/g, '-').replace(/&amp;/g, '&');
}

function siteTsv(calc, values) {
  const c = CALCS[calc];
  const elements = {};
  for (const f of c.fields) elements[f] = { value: values[f] == null ? '' : values[f] };
  forms = [{ getAttribute: () => calc, elements, addEventListener: () => {} }];
  ready();   // the page wires the form and runs it once
  const html = outputs[c.out].innerHTML;
  if (html.indexOf('osa-calc-hint') >= 0) return 'none\n';
  const lines = [];
  const dl = html.match(/<dl class="osa-calc-result">([\s\S]*?)<\/dl>/);
  if (dl) {
    const re = /<dt>([\s\S]*?)<\/dt><dd>([\s\S]*?)<\/dd>/g;
    let m;
    while ((m = re.exec(dl[1]))) lines.push(text(m[1]) + '\t' + text(m[2]));
  }
  const thead = html.match(/<thead><tr>([\s\S]*?)<\/tr><\/thead>/);
  if (thead) lines.push([...thead[1].matchAll(/<th>([\s\S]*?)<\/th>/g)].map((m) => text(m[1])).join('\t'));
  const tbody = html.match(/<tbody>([\s\S]*?)<\/tbody>/);
  if (tbody) {
    for (const tr of tbody[1].match(/<tr>[\s\S]*?<\/tr>/g) || [])
      lines.push([...tr.matchAll(/<td>([\s\S]*?)<\/td>/g)].map((m) => text(m[1])).join('\t'));
  }
  const note = html.match(/<p class="osa-calc-note">([\s\S]*?)<\/p>/);
  if (note) lines.push('note\t' + text(note[1]));
  return lines.join('\n') + '\n';
}

function ottTsv(calc, values) {
  const c = CALCS[calc];
  const args = [c.util, '--tsv'];
  for (const f of c.fields) if (values[f] != null) args.push('--' + f, String(values[f]));
  let out;
  try {
    out = execFileSync(ottUtils, args, { encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'] });
  } catch (e) {
    out = e.stdout || '';
  }
  return out.split('\n').filter((l) => !l.startsWith('extra\t')).join('\n');
}

// ---- the cases ----
const cases = [
  ['average-down', { held: '100', avg: '20', add: '100', price: '14', target: '22' }],
  ['average-down', { held: '100', avg: '20', add: '50', price: '25' }],                       // raises the average
  ['average-down', { held: '1,000', avg: '$12.345', add: '333', price: '10.005', target: '15%' }],
  ['average-down', { held: '0', avg: '0', add: '10', price: '1.005' }],
  ['average-down', { held: '100', avg: '20', add: '100', price: '0' }],                       // no result
  ['average-down', { held: '', avg: '20', add: '100', price: '14' }],                         // missing
  ['average-down', { held: '12abc', avg: '20', add: '-12', price: '14', target: '-5' }],
  ['average-down', { held: '1e3', avg: '2.675', add: '0.5', price: '2.665', target: 'abc' }],
  ['price-targets', { price: '25', shares: '100', tp: '', sl: '' }],
  ['price-targets', { price: '1.005', shares: '333', tp: '2.5, 0.1 abc 3', sl: '0.125 7' }],
  ['price-targets', { price: '1234567.891', shares: '0.5', tp: '-3', sl: '100 150' }],
  ['price-targets', { price: '25', shares: '0' }],
  ['dt-targets', { price: '25' }],
  ['dt-targets', { price: '0.615' }],
  ['dt-targets', { price: '8.345' }],
  ['dt-targets', { price: '-1' }],
  ['percent-change', { start: '20', end: '23.5' }],
  ['percent-change', { start: '100', end: '50' }],
  ['percent-change', { start: '100', end: '100' }],
  ['percent-change', { start: '0', end: '5' }],
  ['percent-change', { start: '-50', end: '25' }],
  ['percent-change', { start: '3', end: '3.000000001' }],
  ['percent-change', { start: '1000000', end: '-0.001' }],
  ['pl-return', { buy: '20', shares: '100', sell: '23.5' }],
  ['pl-return', { buy: '20', shares: '100', sell: '-1' }],
  ['pl-return', { buy: '0.125', shares: '7', sell: '0.1' }],
  ['pl-return', { buy: '20', shares: '100' }],
];

// seeded random cases (a fixed LCG: the same cases every run)
let seed = 20261208;
function rnd() { seed = (seed * 1103515245 + 12345) % 2147483648; return seed / 2147483648; }
function price() {
  const r = rnd();
  const v = r < 0.3 ? rnd() * 5 : r < 0.8 ? rnd() * 500 : rnd() * 100000;
  const d = Math.floor(rnd() * 5);   // 0 to 4 decimals typed
  return v.toFixed(d);
}
function qty() { return String(Math.floor(rnd() * 5000) + (rnd() < 0.2 ? 0.5 : 0)); }
for (let i = 0; i < 400; i++) {
  cases.push(['average-down', { held: qty(), avg: price(), add: qty(), price: price(), target: rnd() < 0.5 ? price() : '' }]);
  cases.push(['price-targets', { price: price(), shares: qty(), tp: rnd() < 0.5 ? '' : (rnd() * 20).toFixed(1) + ' ' + (rnd() * 20).toFixed(2),
    sl: rnd() < 0.5 ? '' : (rnd() * 10).toFixed(1) }]);
  cases.push(['dt-targets', { price: price() }]);
  cases.push(['percent-change', { start: price(), end: price() }]);
  cases.push(['pl-return', { buy: price(), shares: qty(), sell: price() }]);
}

let bad = 0;
const per = {};
for (const [calc, values] of cases) {
  const want = siteTsv(calc, values), got = ottTsv(calc, values);
  per[calc] = (per[calc] || 0) + 1;
  if (want !== got) {
    if (bad++ < 10) {
      console.log('FAIL ' + calc + ' ' + JSON.stringify(values));
      console.log('  site:\n    ' + want.trimEnd().split('\n').join('\n    '));
      console.log('  ott:\n    ' + got.trimEnd().split('\n').join('\n    '));
    }
  }
}
for (const k of Object.keys(per)) console.log((bad ? '     ' : 'ok   ') + k + ': ' + per[k] + ' cases');
if (bad) { console.log('FAIL ' + bad + ' of ' + cases.length + ' cases differ from the site'); process.exit(1); }
console.log('all ' + cases.length + ' cases match the site');
