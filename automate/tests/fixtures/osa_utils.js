/* OSA Utility Programs - client-side calculators (no server round trip).
 * The math is ported from open_stock/bash/calculators. Each page has one or more
 * <form data-osa-calc="..."> blocks and a matching results container; this wires them so the
 * results update as you type and on submit. */
(function () {
  'use strict';

  function num(v) {
    var n = parseFloat(String(v == null ? '' : v).replace(/[$,%\s]/g, ''));
    return isFinite(n) ? n : NaN;
  }
  function list(v) {
    return String(v == null ? '' : v).split(/[\s,]+/).map(num).filter(function (n) { return isFinite(n); });
  }
  function money(v) {
    if (!isFinite(v)) return '--';
    return (v < 0 ? '-$' : '$') + Math.abs(v).toLocaleString('en-US', { minimumFractionDigits: 2, maximumFractionDigits: 2 });
  }
  function n2(v) { return isFinite(v) ? v.toLocaleString('en-US', { minimumFractionDigits: 2, maximumFractionDigits: 2 }) : '--'; }
  function pct(v) { return isFinite(v) ? (v >= 0 ? '+' : '') + v.toFixed(2) + '%' : '--'; }
  function cls(v) { return v > 0 ? ' class="osa-pos"' : (v < 0 ? ' class="osa-neg"' : ''); }
  function val(form, name) { var f = form.elements[name]; return f ? f.value : ''; }

  function render(id, rows, note) {
    var el = document.getElementById(id);
    if (!el) return;
    if (rows === null) { el.innerHTML = '<p class="osa-calc-hint">Enter the values above to see the result.</p>'; return; }
    var html = '<dl class="osa-calc-result">';
    rows.forEach(function (r) { html += '<dt>' + r[0] + '</dt><dd>' + r[1] + '</dd>'; });
    html += '</dl>';
    if (note) html += '<p class="osa-calc-note">' + note + '</p>';
    el.innerHTML = html;
  }
  function renderTable(id, head, rows, note) {
    var el = document.getElementById(id);
    if (!el) return;
    if (rows === null || !rows.length) { el.innerHTML = '<p class="osa-calc-hint">Enter the values above to see the result.</p>'; return; }
    var html = '<div class="osa-update-table-wrap"><table class="table osa-update-table osa-calc-table"><thead><tr>';
    head.forEach(function (h) { html += '<th>' + h + '</th>'; });
    html += '</tr></thead><tbody>';
    rows.forEach(function (r) {
      html += '<tr>';
      r.forEach(function (c) { html += '<td>' + c + '</td>'; });
      html += '</tr>';
    });
    html += '</tbody></table></div>';
    if (note) html += '<p class="osa-calc-note">' + note + '</p>';
    el.innerHTML = html;
  }

  // --- Average down -------------------------------------------------------
  function averageDown(form) {
    var held = num(val(form, 'held')), avg = num(val(form, 'avg'));
    var add = num(val(form, 'add')), price = num(val(form, 'price'));
    var target = num(val(form, 'target'));
    if (![held, avg, add, price].every(isFinite) || (held + add) <= 0 || price <= 0) { render('osa-avgdown-out', null); return; }
    var totalShares = held + add;
    var totalCost = held * avg + add * price;
    var newAvg = totalCost / totalShares;
    var cashToAdd = add * price;
    var beBefore = (avg / price - 1) * 100;   // rise from current price to break even, position as-is
    var beAfter = (newAvg / price - 1) * 100;  // rise to break even after averaging down
    var rows = [
      ['New average cost', '<strong>' + money(newAvg) + '</strong> / share'],
      ['Total shares', n2(totalShares)],
      ['Total cost basis', money(totalCost)],
      ['Cash to add', money(cashToAdd)],
      ['Break-even price', money(newAvg)],
      ['Move to break even &mdash; before', '<span' + cls(-beBefore) + '>' + pct(beBefore) + '</span>'],
      ['Move to break even &mdash; after', '<span' + cls(-beAfter) + '>' + pct(beAfter) + '</span>']
    ];
    var note;
    if (price < avg) {
      note = 'Averaging down lowers your break-even from ' + money(avg) + ' to ' + money(newAvg) +
             ' &mdash; the price has to rise ' + pct(beAfter) + ' to break even instead of ' + pct(beBefore) + '.';
    } else {
      note = 'The add price is at or above your current average, so this <em>raises</em> your average cost. Averaging down means buying below your average.';
    }
    if (isFinite(target) && target > 0) {
      var plBefore = (target - avg) * held;
      var plAfter = (target - newAvg) * totalShares;
      rows.push(['At target ' + money(target) + ' &mdash; P/L before', '<span' + cls(plBefore) + '>' + money(plBefore) + ' (' + pct((target / avg - 1) * 100) + ')</span>']);
      rows.push(['At target ' + money(target) + ' &mdash; P/L after', '<span' + cls(plAfter) + '>' + money(plAfter) + ' (' + pct((target / newAvg - 1) * 100) + ')</span>']);
    }
    render('osa-avgdown-out', rows, note);
  }

  // --- Price targets (take profit / stop loss) ---------------------------
  function priceTargets(form) {
    var price = num(val(form, 'price')), shares = num(val(form, 'shares'));
    var tps = list(val(form, 'tp')), sls = list(val(form, 'sl'));
    if (!tps.length) tps = [3, 5, 7, 10];
    if (!sls.length) sls = [3, 5, 7];
    if (!isFinite(price) || price <= 0 || !isFinite(shares) || shares <= 0) { renderTable('osa-targets-out', [], null); return; }
    var rows = [];
    rows.push(['<strong>Start</strong>', money(price), n2(shares) + ' shares', '<strong>' + money(price * shares) + '</strong> cost']);
    tps.forEach(function (tp) {
      var t = price + (tp / 100) * price, gain = (t - price) * shares;
      rows.push(['Take profit +' + tp + '%', money(t), n2(shares) + ' shares', '<span class="osa-pos">' + money(gain) + '</span>']);
    });
    sls.forEach(function (sl) {
      var s = price - (sl / 100) * price, loss = (s - price) * shares;
      rows.push(['Stop loss -' + sl + '%', money(s), n2(shares) + ' shares', '<span class="osa-neg">' + money(loss) + '</span>']);
    });
    renderTable('osa-targets-out', ['Level', 'Price', 'Size', 'Gain / loss'], rows);
  }

  // --- Day trade price targets (fixed +10% / -7%) ------------------------
  function dtTargets(form) {
    var price = num(val(form, 'price'));
    if (!isFinite(price) || price <= 0) { render('osa-dt-out', null); return; }
    var tp = price + price * 0.10, sl = price - price * 0.07;
    render('osa-dt-out', [
      ['Current price', money(price)],
      ['Take profit (+10%)', '<span class="osa-pos">' + money(tp) + '</span>'],
      ['Stop loss (-7%)', '<span class="osa-neg">' + money(sl) + '</span>']
    ], 'The OSA day trade defaults: take profit at +10%, stop out at -7%.');
  }

  // --- Percent change -----------------------------------------------------
  function percentChange(form) {
    var start = num(val(form, 'start')), end = num(val(form, 'end'));
    if (!isFinite(start) || !isFinite(end) || start === 0) { render('osa-pct-out', null); return; }
    var diff = end - start;
    var change = (diff / start) * 100;
    var word = diff > 0 ? 'increase' : (diff < 0 ? 'decrease' : 'no change');
    render('osa-pct-out', [
      ['Starting value', n2(start)],
      ['Ending value', n2(end)],
      ['Difference', '<span' + cls(diff) + '>' + (diff >= 0 ? '+' : '') + n2(diff) + '</span>'],
      ['Percent change', '<span' + cls(change) + '><strong>' + pct(change) + '</strong></span>'],
      ['Ending as % of start', n2((end / start) * 100) + '%']
    ], 'From ' + n2(start) + ' to ' + n2(end) + ' is a ' + Math.abs(change).toFixed(2) + '% ' + word + '.');
  }

  // --- Profit / loss return ----------------------------------------------
  function plReturn(form) {
    var buy = num(val(form, 'buy')), shares = num(val(form, 'shares')), sell = num(val(form, 'sell'));
    if (!isFinite(buy) || buy <= 0 || !isFinite(shares) || shares <= 0 || !isFinite(sell)) { render('osa-pl-out', null); return; }
    var perShare = sell - buy, total = perShare * shares, pctRet = ((sell - buy) / buy) * 100;
    render('osa-pl-out', [
      ['Purchase price', money(buy)],
      ['Shares', n2(shares)],
      ['Sale price', money(sell)],
      ['Cost basis', money(buy * shares)],
      ['Proceeds', money(sell * shares)],
      ['Profit / loss per share', '<span' + cls(perShare) + '>' + money(perShare) + '</span>'],
      ['Profit / loss total', '<span' + cls(total) + '><strong>' + money(total) + '</strong></span>'],
      ['Return', '<span' + cls(pctRet) + '><strong>' + pct(pctRet) + '</strong></span>']
    ]);
  }

  var handlers = {
    'average-down': averageDown,
    'price-targets': priceTargets,
    'dt-targets': dtTargets,
    'percent-change': percentChange,
    'pl-return': plReturn
  };

  document.addEventListener('DOMContentLoaded', function () {
    document.querySelectorAll('form[data-osa-calc]').forEach(function (form) {
      var fn = handlers[form.getAttribute('data-osa-calc')];
      if (!fn) return;
      var run = function () { fn(form); };
      form.addEventListener('input', run);
      form.addEventListener('submit', function (e) { e.preventDefault(); run(); });
      run();
    });
  });
})();
