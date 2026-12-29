/* Browser-check scenario for the local UI tests.
 *
 * The page-side helpers record checks in window.__checks; every eval returns a
 * small report that test/browser/run.mjs requires to have no failed checks.
 */
export function buildScenario() {
	const actions = [];
	const wait = (ms) => actions.push({ type: 'wait', ms });
	const shot = (name, full = false) => actions.push({ type: 'shot', name, ...(full ? { full: true } : {}) });
	const ev = (label, js) => actions.push({ type: 'eval', label, js });

	wait(1800);
	ev(
		'install helpers',
		`
window.__checks = [];
window.t = {
  norm: (s) => (s || '').replace(/\\s+/g, ' ').trim(),
  buttons() { return [...document.querySelectorAll('button')]; },
  clickText(text) {
    const want = text.toLowerCase();
    let b = this.buttons().find((x) => this.norm(x.innerText).toLowerCase() === want);
    if (!b) b = this.buttons().find((x) => this.norm(x.innerText).toLowerCase().includes(want));
    if (!b) throw new Error('button not found: ' + text + ' have: ' + this.buttons().map((x) => this.norm(x.innerText)).join(' | '));
    if (b.disabled) throw new Error('button disabled: ' + text);
    b.click();
    return this.norm(b.innerText);
  },
  clickSel(sel) {
    const el = document.querySelector(sel);
    if (!el) throw new Error('no element ' + sel);
    if (el.disabled) throw new Error('element disabled ' + sel);
    el.click();
    return true;
  },
  set(sel, value, events = ['input', 'change']) {
    const el = document.querySelector(sel);
    if (!el) throw new Error('no element ' + sel);
    const proto = Object.getPrototypeOf(el);
    const desc = Object.getOwnPropertyDescriptor(proto, 'value');
    if (desc && desc.set) desc.set.call(el, String(value));
    else el.value = String(value);
    for (const ev of events) el.dispatchEvent(new Event(ev, { bubbles: true }));
    return el.value;
  },
  body() { return this.norm(document.body.innerText); },
  check(name, cond, detail = '') {
    window.__checks.push({ name, ok: !!cond, detail: String(detail) });
  },
  report() {
    const c = window.__checks;
    window.__checks = [];
    return { total: c.length, passed: c.filter((x) => x.ok).length, failed: c.filter((x) => !x.ok) };
  },
  async requests() {
    const r = await fetch('/__requests');
    return await r.json();
  },
  async last(path, method) {
    const reqs = await this.requests();
    return reqs.filter((r) => r.path === path && (!method || r.method === method)).slice(-1)[0] || null;
  },
  statsOverflow() {
    const bad = [];
    for (const stats of document.querySelectorAll('.stats')) {
      const r = stats.getBoundingClientRect();
      for (const st of stats.querySelectorAll(':scope > .stat')) {
        for (const ch of st.querySelectorAll('.stat-title,.stat-value,.stat-desc')) {
          const cr = ch.getBoundingClientRect();
          if (cr.right > r.right + 0.5 || cr.left < r.left - 0.5) {
            bad.push((ch.className || '') + ': ' + ch.innerText.slice(0, 30));
          }
        }
      }
    }
    return bad;
  },
  async wait(ms) { return new Promise((r) => setTimeout(r, ms)); }
};
return 'helpers installed';
`
	);

	// Login: wrong password first, then the real admin/admin.
	ev(
		'login wrong password',
		`
t.set('#user', 'admin');
t.set('#pwd', 'wrong');
t.clickText('Login');
await t.wait(450);
t.check('wrong password shown in login form', document.querySelector('form [role="alert"]')?.innerText.includes('Wrong username or password'));
t.check('still on login', document.querySelector('#user') !== null);
return t.report();
`
	);
	ev(
		'login admin/admin',
		`
t.set('#user', 'admin');
t.set('#pwd', 'admin');
t.clickText('Login');
await t.wait(1500);
t.check('landed on /trainer', location.pathname === '/trainer', location.pathname);
t.check('login form gone', document.querySelector('#user') === null);
const body = t.body();
t.check('login error cleared', !body.includes('Wrong username or password'));
t.check('idle shows wizard instead of live game', body.includes('Choose how to count progress') && !body.includes('Last session'), body.slice(0, 400));
t.check('idle wizard hides level step until Next', !body.includes('Where should the game start?'));
t.check('sensor ready row shown', body.includes('Sensor ready') && body.includes('62 mm depth'));
const steps = document.querySelector('.setup-steps').getBoundingClientRect();
const sensor = document.querySelector('.sensor-panel').getBoundingClientRect();
t.check('sensor beside setup on desktop, above on mobile', innerWidth >= 900 ? sensor.left >= steps.right : sensor.bottom <= steps.top);
t.check('Choose level visible without scrolling', t.buttons().find(x => t.norm(x.innerText) === 'Choose level').getBoundingClientRect().bottom <= innerHeight);
t.check('calibration details collapsed by default', !document.querySelector('.sensor-panel details').open);
t.check('sound feature removed', !t.buttons().some((x) => t.norm(x.innerText).includes('SOUND')));
t.check('no horizontal overflow', document.documentElement.scrollWidth <= window.innerWidth + 1, document.documentElement.scrollWidth + ' vs ' + window.innerWidth);
return t.report();
`
	);
	wait(500);
	shot('trainer-top');

	ev(
		'navigation structure',
		`
const links = [...document.querySelectorAll('.primary-nav a[href]')];
const menu = links.map((a) => a.getAttribute('href'));
t.check('menu has the three areas', menu.join('|') === '/trainer|/game|/settings', JSON.stringify(menu));
t.check('menu labels are clear', links.map((a) => t.norm(a.textContent)).join('|') === 'Play|Game settings|Settings', links.map((a) => t.norm(a.textContent)).join('|'));
t.check('Play highlighted', links[0].getAttribute('aria-current') === 'page');
t.check('main links visible without opening a menu', links.every(link => {
  const r = link.getBoundingClientRect();
  return r.width >= 44 && r.height >= 44 && r.left >= 0 && r.right <= innerWidth && r.top >= 0 && r.bottom <= innerHeight;
}));
if (innerWidth < 1024) {
  const nav = document.querySelector('.primary-nav').getBoundingClientRect();
  t.check('primary action clear of bottom navigation', document.querySelector('.setup-steps .btn-primary').getBoundingClientRect().bottom <= nav.top);
}
document.querySelector('.primary-nav a[href="/settings"]').click();
await t.wait(1000);
t.check('Settings highlighted', links[2].getAttribute('aria-current') === 'page');
t.check('account available in Settings', t.buttons().some(b => t.norm(b.innerText) === 'Log out' && b.offsetWidth > 0));
t.check('on /settings', location.pathname === '/settings', location.pathname);
const hub = [...document.querySelectorAll('a.settings-link')].map((a) => a.getAttribute('href'));
t.check('settings hub groups pages', ['/setup', '/wifi/sta', '/connections/ntp', '/system/status', '/user'].every((h) => hub.includes(h)), JSON.stringify(hub));
t.check('settings hub hides ethernet when off', !hub.includes('/ethernet'));
t.check('settings hub headings', ['Device', 'Network', 'System'].every((h) => t.body().toLowerCase().includes(h.toLowerCase())), t.body().slice(0, 300));
document.querySelector('a.settings-link[href="/wifi/sta"]').click();
await t.wait(1300);
t.check('on wifi station', location.pathname === '/wifi/sta', location.pathname);
const tabs = [...document.querySelectorAll('.section-tabs a')].map((a) => t.norm(a.innerText));
t.check('wifi tabs shown', tabs.join('|') === 'Station|Access Point', tabs.join('|'));
t.check('station tab active', document.querySelector('.section-tabs a[aria-current="page"]')?.getAttribute('href') === '/wifi/sta');
document.querySelector('.section-tabs a[href="/wifi/ap"]').click();
await t.wait(1300);
t.check('ap tab navigates', location.pathname === '/wifi/ap', location.pathname);
t.check('ap tab active', document.querySelector('.section-tabs a[aria-current="page"]')?.getAttribute('href') === '/wifi/ap');
document.querySelector('.primary-nav a[href="/trainer"]').click();
await t.wait(1300);
t.check('back on trainer', location.pathname === '/trainer', location.pathname);
return t.report();
`
	);

	ev(
		'trainer controls present',
		`
t.check('idle wizard shows style choices', t.buttons().some((x) => t.norm(x.innerText).startsWith('Hold')) && t.buttons().some((x) => t.norm(x.innerText).startsWith('Reps')));
t.check('stop game absent while idle', !t.buttons().some((x) => t.norm(x.innerText) === 'Stop game'));
t.check('display card moved to settings', document.querySelector('#brightness') === null);
return t.report();
`
	);

	ev(
		'quick game setup and presets',
		`
t.buttons().find((x) => t.norm(x.innerText).startsWith('Reps')).click();
await t.wait(500);
let reqs = await t.requests();
let modeSave = reqs.filter((r) => r.path === '/rest/trainerSettings' && r.method === 'POST').slice(-1)[0];
t.check('wizard saved play_mode 1', !!modeSave && modeSave.body.includes('"play_mode":1'), modeSave?.body);
t.clickText('Choose level');
await t.wait(350);
t.check('focus follows step', document.activeElement === document.querySelector('.step-row [aria-current]'));
t.check('step 2 shows levels', t.body().includes('Where should the game start?') && t.body().includes('Level 3'));
t.check('reps hides free play', !t.buttons().some((x) => t.norm(x.innerText).startsWith('Free play')));
t.buttons().find((x) => t.norm(x.innerText).startsWith('Level 3')).click();
await t.wait(500);
reqs = await t.requests();
let goalPost = reqs.filter((r) => r.path === '/rest/trainerState' && r.method === 'POST').slice(-1)[0];
t.check('level tile set goal_level 3', !!goalPost && goalPost.body.includes('"goal_level":3'), goalPost?.body);
t.check('level 3 tile active', t.buttons().find((x) => t.norm(x.innerText).startsWith('Level 3'))?.getAttribute('aria-pressed') === 'true');
t.clickText('Pain & Pleasure');
await t.wait(350);
t.check('pain and pleasure step with no collars', t.body().includes('Which verified collars react') && t.body().includes('No verified collars yet.'), t.body().slice(0, 700));
t.check('pain and pleasure links to shock settings', !!document.querySelector('a[href="/shock"]'));
t.clickText('Review');
await t.wait(350);
t.check('review includes progression and hold duration', t.body().includes('Progression') && t.body().includes('Hold 3.0 s'));
t.check('step 4 review', t.body().includes('Starting level') && t.body().includes('Reps') && t.body().includes('80–100 mm'));
t.check('review shows all roles off', t.body().includes('Pain & Pleasure') && t.body().includes('All off'));
t.clickText('Save this setup as preset');
await t.wait(300);
t.set('#presetName', 'Warm up');
t.clickText('Save preset');
await t.wait(700);
reqs = await t.requests();
const presetPost = reqs.filter((r) => r.path === '/rest/trainerSettings' && r.method === 'POST').slice(-1)[0];
t.check('preset saved with name', !!presetPost && presetPost.body.includes('"game_preset1_name":"Warm up"'), presetPost?.body);
t.check('preset saved with full data', !!presetPost && presetPost.body.includes('"game_preset1_data"') && presetPost.body.includes('lc'), presetPost?.body);
t.check('preset button appears', t.buttons().some((x) => t.norm(x.innerText).startsWith('Warm up')));
t.check('preset summary shown', t.body().includes('Reps · Level 3'), t.body().slice(0, 900));
t.clickText('Back');
await t.wait(250);
t.check('Back returns to Pain & Pleasure', document.querySelector('.step-row [aria-current]')?.innerText.includes('Pain & Pleasure'));
t.clickText('1. Mode');
await t.wait(250);
t.buttons().find((x) => t.norm(x.innerText).startsWith('Hold')).click();
await t.wait(450);
t.clickText('2. Level');
await t.wait(300);
t.buttons().find((x) => t.norm(x.innerText).startsWith('Free play')).click();
await t.wait(450);
t.check('changed away from preset', t.buttons().find((x) => t.norm(x.innerText).startsWith('Free play'))?.getAttribute('aria-pressed') === 'true');
t.buttons().find((x) => t.norm(x.innerText).startsWith('Warm up')).click();
await t.wait(900);
reqs = await t.requests();
const restoredSettings = reqs.filter((r) => r.path === '/rest/trainerSettings' && r.method === 'POST').slice(-1)[0];
const restoredGoal = reqs.filter((r) => r.path === '/rest/trainerState' && r.method === 'POST').slice(-1)[0];
t.check('preset restores play_mode', !!restoredSettings && restoredSettings.body.includes('"play_mode":1'), restoredSettings?.body);
t.check('preset restores starting level', !!restoredGoal && restoredGoal.body.includes('"goal_level":3'), restoredGoal?.body);
t.check('preset jumps to ready step', t.body().includes('Starting level') && t.buttons().some((x) => t.norm(x.innerText) === 'Start game'));
t.check('preset restored count reps', t.body().includes('Reps'));
return t.report();
`
	);

	ev(
		'start and stop game from first page',
		`
t.clickText('Start game');
await t.wait(600);
t.check('stat switches to Session/live', t.body().includes('live'));
t.check('live game site appears', t.body().includes('VL53L4CD') && t.body().includes('10 in the set, 5 left'), t.body().slice(0, 500));
t.check('live readout and peak shown', t.body().includes('62') && t.body().includes('85 mm'));
t.check('goal label shown while running', t.body().includes('Hold 3.0 s between 80 and 100 mm'), t.body().slice(0, 600));
const bad = t.statsOverflow();
t.check('goal precedes stats', document.querySelector('progress').getBoundingClientRect().bottom <= document.querySelector('.stats').getBoundingClientRect().top);
t.check('live stats do not overlap', bad.length === 0, bad.join(' | '));
t.clickText('Reset peak');
await t.wait(450);
t.check('peak display clears', t.body().includes('Peak 0 mm'), t.body().slice(0, 400));
t.check('stop clear of navigation', t.buttons().find(b => t.norm(b.innerText) === 'Stop game').getBoundingClientRect().bottom <= (innerWidth < 1024 ? document.querySelector('.primary-nav').getBoundingClientRect().top : innerHeight));
t.check('stop game shown', t.buttons().some((x) => t.norm(x.innerText) === 'Stop game'));
t.check('game running banner', t.body().includes('Game running'));
t.check('wizard hidden while running', !t.buttons().some((x) => t.norm(x.innerText).startsWith('Hold')));
t.clickText('Stop game');
await t.wait(550);
t.check('stop game gone', !t.buttons().some((x) => t.norm(x.innerText) === 'Stop game'));
t.check('wizard returns at style step', t.body().includes('Choose how to count progress'));
return t.report();
`
	);

	ev(
		'zero from calibration disclosure',
		`
t.clickSel('.sensor-panel summary');
t.check('calibration explains zeroing and shows range', t.body().includes('Makes the current position depth 0 mm') && t.body().includes('88 mm range'));
t.clickText('Set zero here');
await t.wait(450);
t.check('notice appears after zero', t.body().includes('zero set'));
t.check('idle wizard stays visible', t.body().includes('Choose how to count progress'));
return t.report();
`
	);

	ev(
		'advanced style and pacing on Play',
		`
const card = [...document.querySelectorAll('.rounded-box')].find((c) =>
  [...c.querySelectorAll('span')].some((s) => t.norm(s.innerText) === 'Pacing settings')
);
if (!card) throw new Error('Pacing settings card not found');
t.check('advanced settings collapsed by default', document.querySelector('#hold') === null);
card.querySelector('button')?.click();
await t.wait(400);
t.check('advanced settings opens style and pacing', document.querySelector('#hold')?.value === '3.0', document.querySelector('#hold')?.value);
t.check('pacing controls accessible on Play', t.body().includes('Hold time') && !!card.querySelector('#hold'));
t.check('advanced settings has no duplicate mode choices', card.querySelectorAll('.choice-tile').length === 0);
return t.report();
`
	);

	ev(
		'open game settings',
		`
document.querySelector('.primary-nav a[href="/game"]').click();
await t.wait(1300);
t.check('on /game', location.pathname === '/game', location.pathname);
const body = t.body();
t.check('game settings title shown', body.includes('Game settings'));
t.check('style and pacing moved to Play', !body.includes('Style & pacing'));
t.check('game settings sections present', ['Levels & ladder', 'Progression & ending'].every((h) => body.includes(h)), body.slice(0, 500));
t.check('shock settings moved out of game settings', !body.includes('DISABLE ALL SHOCKS'));
t.check('game page no horizontal overflow', document.documentElement.scrollWidth <= window.innerWidth + 1, document.documentElement.scrollWidth + ' vs ' + window.innerWidth);
return t.report();
`
	);

	ev(
		'ladder chart',
		`
const svg = [...document.querySelectorAll('svg')].find((s) => s.querySelectorAll('text').length > 3);
if (!svg) throw new Error('ladder svg not found');
const sr = svg.getBoundingClientRect();
const clipped = [...svg.querySelectorAll('text')].filter((tx) => {
  const r = tx.getBoundingClientRect();
  return r.right > sr.right + 0.5 || r.left < sr.left - 0.5;
});
t.check('ladder labels fit inside the chart', clipped.length === 0, clipped.map((x) => x.textContent.trim()).join(','));
return t.report();
`
	);

	ev(
		'ladder width and count',
		`
const widthEl = document.querySelector('#ladderWidth');
if (!widthEl) throw new Error('band width stepper missing');
t.check('old bands and base sliders removed', !document.querySelector('#ladderBands') && !document.querySelector('#ladderBase'));
const before = Number(t.norm(document.querySelector('#count').value));
t.clickSel('[aria-label="Decrease Number of levels"]');
await t.wait(400);
t.check('level stepper goes down', Number(t.norm(document.querySelector('#count').value)) === before - 1);
let reqs = await t.requests();
let save = reqs.filter((r) => r.path === '/rest/trainerSettings' && r.method === 'POST').slice(-1)[0];
t.check('level step rebuilds ladder', !!save && save.body.includes('"level_count":' + (before - 1)) && save.body.includes('"level1_mm":0'), save?.body);
t.clickSel('[aria-label="Increase Number of levels"]');
await t.wait(450);
t.check('level stepper restores count', Number(t.norm(document.querySelector('#count').value)) === before);
widthEl.scrollIntoView();
t.set('#ladderWidth', '25');
await t.wait(550);
reqs = await t.requests();
save = reqs.filter((r) => r.path === '/rest/trainerSettings' && r.method === 'POST').slice(-1)[0];
t.check('band width saved as 25', !!save && save.body.includes('"ladder_width":25'), save?.body);
t.check('width change rebuilds ladder', !!save && save.body.includes('"level1_max_mm":25'), save?.body);
return t.report();
`
	);
	shot('game-ladder');
	ev('progression navigation', `
t.check('progression has one entry point', document.querySelectorAll('a[href="/game?section=progression"]').length === 1);
t.clickSel('nav.step-row a[href="/game?section=progression"]');
await t.wait(650);
t.check('progression shows order and ending', !!document.querySelector('#order') && !!document.querySelector('#praise') && !document.querySelector('#ladderWidth'));
const order = [...document.querySelectorAll('#order button')];
order[1].click();
await t.wait(450);
t.check('only count down selected', order.map(b => b.getAttribute('aria-pressed')).join() === 'false,true');
order[0].click();
await t.wait(450);
t.check('only climb selected', order.map(b => b.getAttribute('aria-pressed')).join() === 'true,false');
t.check('progression offers return to Play', !!document.querySelector('a.btn[href="/trainer"]'));
t.clickSel('nav.step-row a[href="/game"]');
await t.wait(650);
t.check('levels tab restores ladder', !!document.querySelector('#ladderWidth'));
return t.report();
`);

	ev(
		'open setup from settings',
		`
document.querySelector('.primary-nav a[href="/settings"]').click();
await t.wait(900);
const shockLink = document.querySelector('a.settings-link[href="/shock"]');
t.check('settings hub shows shock output off', !!shockLink && t.norm(shockLink.innerText).includes('Shock output') && t.norm(shockLink.innerText).includes('Off'), shockLink?.innerText);
document.querySelector('a.settings-link[href="/setup"]').click();
await t.wait(1300);
t.check('on /setup', location.pathname === '/setup', location.pathname);
const body = t.body();
t.check('device title shown', body.includes('Device'));
t.check('calibration heading', body.includes('Calibration'));
t.check('display and sensor headings', body.includes('Display') && body.includes('Sensor and board'));
t.check('panel animations heading', body.includes('Panel animations'));
t.check('panel colours heading', body.includes('Panel colours'));
t.check('shock output moved off device page', !body.includes('The shock output'));
t.check('reference slider loaded', document.querySelector('#reference')?.value === '150', document.querySelector('#reference')?.value);
t.check('max depth loaded', document.querySelector('#maxdepth')?.value === '145', document.querySelector('#maxdepth')?.value);
t.check('units loaded', document.querySelector('#units')?.value === '0', document.querySelector('#units')?.value);
t.check('setup no horizontal overflow', document.documentElement.scrollWidth <= window.innerWidth + 1, document.documentElement.scrollWidth + ' vs ' + window.innerWidth);
return t.report();
`
	);
	shot('setup-full', true);

	ev(
		'expand display and sensor cards',
		`
for (const title of ['Display', 'Sensor and board']) {
  const card = [...document.querySelectorAll('.rounded-box')].find((c) =>
    [...c.querySelectorAll('span')].some((s) => t.norm(s.innerText) === title)
  );
  if (!card) throw new Error(title + ' card not found');
  card.querySelector('button')?.click();
}
await t.wait(500);
t.check('display card opens', document.querySelector('#brightness') !== null);
const bad = t.statsOverflow();
t.check('sensor stats do not overlap', bad.length === 0, bad.join(' | '));
return t.report();
`
	);
	ev(
		'brightness and panel on',
		`
t.set('#brightness', '55');
await t.wait(500);
t.check('brightness value updates', document.querySelector('#brightness')?.value === '55', document.querySelector('#brightness')?.value);
t.clickSel('#displayon');
await t.wait(450);
t.check('panel toggle turns off', document.querySelector('#displayon')?.checked === false);
t.clickSel('#displayon');
await t.wait(450);
t.check('panel toggle turns back on', document.querySelector('#displayon')?.checked === true);
const post = await t.last('/rest/trainerSettings', 'POST');
t.check('brightness saved with value 55', !!post && post.body.includes('"display_brightness":55'), post?.body);
return t.report();
`
	);

	ev(
		'units on setup',
		`
t.set('#units', '1');
await t.wait(550);
const reqs = await t.requests();
const save = reqs.filter((r) => r.path === '/rest/trainerSettings' && r.method === 'POST').slice(-1)[0];
t.check('units saved as cm', !!save && save.body.includes('"units":1'), save?.body);
return t.report();
`
	);

	ev(
		'open shock output from settings',
		`
document.querySelector('.primary-nav a[href="/settings"]').click();
await t.wait(900);
const shockLink = document.querySelector('a.settings-link[href="/shock"]');
t.check('settings hub still lists shock output', !!shockLink && t.norm(shockLink.innerText).includes('Shock output'));
shockLink.click();
await t.wait(1300);
t.check('on /shock', location.pathname === '/shock', location.pathname);
const body = t.body();
t.check('shock page title', body.includes('Shock output'));
t.check('shock heading', body.includes('The shock output'));
t.check('shock off by default', body.includes('Off. Nothing is transmitted.'));
t.check('shock model select disabled on CaiXianlin', document.querySelector('#shockmodel')?.value === '0' && document.querySelector('#shockmodel')?.disabled === true, document.querySelector('#shockmodel')?.value);
t.check('shock rx pin input value', document.querySelector('#shockrxpin')?.value === '2', document.querySelector('#shockrxpin')?.value);
t.check('legacy receiver id and channel inputs gone', document.querySelector('#shockid') === null && document.querySelector('#shockchannel') === null);
t.check('shock caps shown', document.querySelector('#shockintensity')?.value === '30' && document.querySelector('#shockduration')?.value === '2000' && document.querySelector('#shockgap')?.value === '500');
t.check('panic button present and enabled', t.buttons().some((x) => t.norm(x.innerText) === 'DISABLE ALL SHOCKS' && !x.disabled));
t.check('add remote button present instead of learn', t.buttons().some((x) => t.norm(x.innerText) === 'Add remote') && !t.buttons().some((x) => t.norm(x.innerText) === 'Learn from remote'));
t.check('no remotes yet', body.includes('No remotes yet.'));
t.check('shock page no horizontal overflow', document.documentElement.scrollWidth <= window.innerWidth + 1, document.documentElement.scrollWidth + ' vs ' + window.innerWidth);
return t.report();
`
	);

	ev(
		'enable shocks',
		`
t.clickSel('#shockenabled');
await t.wait(700);
t.check('enable checkbox is on', document.querySelector('#shockenabled')?.checked === true);
t.check('armed line shows model and caps', t.body().includes('Armed: CaiXianlin, at most 30 % for 2000 ms, one command every 500 ms.'), t.body().slice(0, 700));
const post = await t.last('/rest/trainerSettings', 'POST');
t.check('enable posted shock_enabled true', !!post && post.body.includes('"shock_enabled":true'), post?.body);
return t.report();
`
	);
	shot('setup-shock-armed');

	ev(
		'settings hub reflects armed shocks',
		`
document.querySelector('.primary-nav a[href="/settings"]').click();
await t.wait(1000);
const shockLink = document.querySelector('a.settings-link[href="/shock"]');
t.check('settings hub shows shock armed', !!shockLink && t.norm(shockLink.innerText).includes('Armed'), shockLink?.innerText);
shockLink.click();
await t.wait(1200);
t.check('back on shock page', location.pathname === '/shock', location.pathname);
return t.report();
`
	);

	ev(
		'clone remote',
		`
t.clickText('Add remote');
await t.wait(300);
t.set('#newremoteid', '1234');
t.clickText('Copy remote');
await t.wait(650);
t.check('collar row appears', !!document.querySelector('[aria-label="Collar label"]'));
t.check('remote group shows cloned id', t.norm(document.querySelector('.shock-remote-id-value')?.innerText) === '0x04D2', document.querySelector('.shock-remote-id-value')?.innerText);
t.check('remote id is read only', document.querySelector('.remote-id-input') === null);
t.check('collar starts unverified', t.body().includes('unverified') && document.querySelector('#collarrole1') === null);
t.check('copied remote is marked and has no pairing', t.body().includes('Copied remote') && !t.buttons().some((x) => t.norm(x.innerText) === 'Pairing signal'));
t.check('test sound enabled while armed', t.buttons().find((x) => t.norm(x.innerText) === 'Test sound')?.disabled === false);
t.clickText('Add channel');
await t.wait(650);
t.check('second channel row added', document.querySelectorAll('[aria-label="Collar label"]').length === 2);
t.check('second channel is CH2 and locked', document.querySelector('#collarchannel2')?.value === '1' && document.querySelector('#collarchannel2')?.disabled === true, document.querySelector('#collarchannel2')?.value);
const channelSave = await t.last('/rest/trainerSettings', 'POST');
t.check('second channel shares remote id', !!channelSave && channelSave.body.includes('"shock_collar2_remote_id":1234'), channelSave?.body);
const deletes = t.buttons().filter((x) => t.norm(x.innerText) === 'Delete');
deletes[1].click();
await t.wait(650);
t.check('role select removed from shock config', document.querySelector('#collarrole1') === null);
return t.report();
`
	);

	ev(
		'pair new collar',
		`
t.clickText('Add remote');
await t.wait(300);
t.clickText('Create board remote');
await t.wait(700);
t.check('board remote group added', document.querySelectorAll('[aria-label="Collar label"]').length === 2 && t.body().includes('Board remote'));
const remoteIds = [...document.querySelectorAll('.shock-remote-id-value')].map((el) => t.norm(el.innerText));
t.check('board remote has random non-zero id', remoteIds.length === 2 && remoteIds[1] !== '0x0000' && remoteIds[1] !== '0x04D2', remoteIds.join(','));
t.check('pairing instructions shown', t.body().includes('Pairing ID 0x'));
t.check('only board remote has pairing signal', t.buttons().filter((x) => t.norm(x.innerText) === 'Pairing signal').length === 1);
const pairBtn = t.buttons().filter((x) => t.norm(x.innerText) === 'Pairing signal').slice(-1)[0];
t.check('pairing signal enabled', !!pairBtn && !pairBtn.disabled);
pairBtn.click();
await t.wait(650);
const pairReq = await t.last('/rest/shock/pair', 'POST');
t.check('pairing signal sent for collar 2', !!pairReq && pairReq.body === '{"collar":2}' && pairReq.status === 200, pairReq?.body);
t.check('pairing leaves collar unverified', t.norm(document.querySelectorAll('.badge')[1]?.innerText) === 'unverified', document.querySelectorAll('.badge')[1]?.innerText);
const deletes = t.buttons().filter((x) => t.norm(x.innerText) === 'Delete');
deletes[1].click();
await t.wait(650);
t.check('pairing collar removed', document.querySelectorAll('[aria-label="Collar label"]').length === 1);
return t.report();
`
	);

	ev(
		'test sound',
		`
t.clickText('Test sound');
await t.wait(700);
const reqs = await t.requests();
const fire = reqs.filter((r) => r.path === '/rest/shock/fire').slice(-1)[0];
t.check('fire request sent once', reqs.filter((r) => r.path === '/rest/shock/fire').length === 1, String(reqs.filter((r) => r.path === '/rest/shock/fire').length));
t.check('fire payload is a sound on collar 1', !!fire && fire.body === '{"collar":1,"type":"sound","intensity":0,"duration_ms":300}', fire?.body);
t.check('fire accepted', fire?.status === 200, String(fire?.status));
t.check('test sound toast appears', t.body().includes('Test sound sent'), t.body().slice(-250));
t.check('collar marked verified', t.norm(document.querySelector('.badge')?.innerText) === 'verified', document.querySelector('.badge')?.innerText);
t.check('button back to Test sound', t.buttons().some((x) => t.norm(x.innerText) === 'Test sound'));
t.check('pairing controls hidden after verification', !t.buttons().some((x) => t.norm(x.innerText) === 'Pairing signal'));
return t.report();
`
	);

	ev(
		'pair second channel on board remote',
		`
t.clickText('Add remote');
await t.wait(300);
t.clickText('Create board remote');
await t.wait(700);
t.check('new board remote offers pairing', t.buttons().filter((x) => t.norm(x.innerText) === 'Pairing signal').length === 1);
const testButtons = t.buttons().filter((x) => t.norm(x.innerText) === 'Test sound');
testButtons[1].click();
await t.wait(700);
t.check('first channel on board remote verified', t.norm(document.querySelectorAll('.badge')[1]?.innerText) === 'verified', document.querySelectorAll('.badge')[1]?.innerText);
t.clickText('Add channel');
await t.wait(700);
const pairButtons = t.buttons().filter((x) => t.norm(x.innerText) === 'Pairing signal');
t.check('unverified second channel still offers pairing', pairButtons.length === 1, String(pairButtons.length));
pairButtons[0].click();
await t.wait(650);
const pairReq = await t.last('/rest/shock/pair', 'POST');
t.check('pairing signal sent for second channel', pairReq?.body === '{"collar":3}' && pairReq?.status === 200, pairReq?.body);
return t.report();
`
	);

	ev(
		'panic button',
		`
t.clickText('DISABLE ALL SHOCKS');
await t.wait(1000);
t.check('checkbox turns off', document.querySelector('#shockenabled')?.checked === false);
t.check('status returns to Off', t.body().includes('Off. Nothing is transmitted.'));
t.check('panic button still enabled', t.buttons().find((x) => t.norm(x.innerText) === 'DISABLE ALL SHOCKS')?.disabled === false);
t.check('stop toast appears', t.body().includes('Stop requested; output disabled'), t.body().slice(-300));
const reqs = await t.requests();
const stop = reqs.filter((r) => r.path === '/rest/shock/stop').slice(-1)[0];
t.check('stop endpoint called', !!stop && stop.status === 200, stop ? stop.method + ' ' + stop.status : 'none');
const save = reqs.filter((r) => r.path === '/rest/trainerSettings' && r.method === 'POST').slice(-1)[0];
t.check('disable persisted shock_enabled false', !!save && save.body.includes('"shock_enabled":false'), save?.body);
t.check('setup shock frame count', t.body().includes('6 frames sent, 1 refused.'), t.body().slice(-500));
return t.report();
`
	);

	ev(
		'shock settings save',
		`
t.check('shock model stays disabled', document.querySelector('#shockmodel')?.disabled === true);
t.set('#shockrxpin', '5');
await t.wait(650);
let reqs = await t.requests();
let save = reqs.filter((r) => r.path === '/rest/trainerSettings' && r.method === 'POST').slice(-1)[0];
t.check('shock rx pin saved as 5', !!save && save.body.includes('"shock_rx_pin":5'), save?.body);
t.check('remote id stays read only', document.querySelector('.remote-id-input') === null && t.norm(document.querySelector('.shock-remote-id-value')?.innerText) === '0x04D2');
t.check('channel stays locked', document.querySelector('#collarchannel1')?.disabled === true);
return t.report();
`
	);

	ev(
		'back to trainer',
		`
document.querySelector('.primary-nav a[href="/trainer"]').click();
await t.wait(1200);
t.check('back on /trainer', location.pathname === '/trainer', location.pathname);
const body = t.body();
t.check('idle trainer shows the wizard', body.includes('Choose how to count progress'), body.slice(0, 250));
t.check('trainer page no horizontal overflow', document.documentElement.scrollWidth <= window.innerWidth + 1, document.documentElement.scrollWidth + ' vs ' + window.innerWidth);
return t.report();
`
	);

	ev(
		'assign role in game setup',
		`
document.querySelector('.primary-nav a[href="/settings"]').click();
await t.wait(900);
document.querySelector('a.settings-link[href="/shock"]').click();
await t.wait(1200);
if (!document.querySelector('#shockenabled')?.checked) {
  document.querySelector('#shockenabled').click();
  await t.wait(600);
}
document.querySelector('.primary-nav a[href="/trainer"]').click();
await t.wait(1200);
t.clickText('3. Pain & Pleasure');
await t.wait(350);
t.check('verified collar listed in pain and pleasure step', t.body().includes('Collar 1') && t.body().includes('CH1') && t.body().includes('0x04D2'));
const identifyBtn = document.querySelector('.role-identify');
t.check('identify button enabled with shock output on', !!identifyBtn && !identifyBtn.disabled);
identifyBtn.click();
await t.wait(700);
const identifyReq = await t.last('/rest/shock/fire', 'POST');
t.check('identify sends a sound beep for collar 1', !!identifyReq && identifyReq.body === '{"collar":1,"type":"sound","intensity":0,"duration_ms":300}' && identifyReq.status === 200, identifyReq?.body);
t.check('identify toast appears', t.body().includes('Identify beep sent'), t.body().slice(-250));
t.check('four role choices shown', ['Off', 'Pain', 'Pleasure', 'Both'].every((label) => t.buttons().some((x) => t.norm(x.innerText) === label)));
t.buttons().find((x) => t.norm(x.innerText) === 'Both').click();
await t.wait(650);
const reqs = await t.requests();
const save = reqs.filter((r) => r.path === '/rest/trainerSettings' && r.method === 'POST').slice(-1)[0];
t.check('game role saved keyed by remote and channel', !!save && save.body.includes('"game_shock_role_count":1') && save.body.includes('"game_shock_role1_key":4936') && save.body.includes('"game_shock_role1_role":3'), save?.body);
t.check('both choice is active', t.buttons().find((x) => t.norm(x.innerText) === 'Both')?.getAttribute('aria-pressed') === 'true');
t.clickText('Review');
await t.wait(350);
t.check('review shows assigned role', t.body().includes('Collar 1: Both'));
t.clickText('Save this setup as preset');
await t.wait(300);
t.set('#presetName', 'Both game');
t.clickText('Save preset');
await t.wait(700);
const saved = (await t.requests()).filter((r) => r.path === '/rest/trainerSettings' && r.method === 'POST').slice(-1)[0];
t.check('preset includes pain and pleasure roles', !!saved && saved.body.includes('game_preset2_data') && saved.body.includes('4936,3'), saved?.body);
return t.report();
`
	);

	ev(
		'manual actions in live session',
		`
t.clickText('Start game');
await t.wait(650);
const levelEl = document.querySelector('#shockmanualintensity');
t.check('live action strip shows punishment level', !!levelEl && t.norm(levelEl.innerText) === '30 %', levelEl?.innerText);
const shockBtn = document.querySelector('.live-action-shock');
const warningBtn = document.querySelector('.live-action-warning');
const pleasureBtn = document.querySelector('.live-action-pleasure');
t.check('all three actions enabled with both role', !!shockBtn && !shockBtn.disabled && !!warningBtn && !warningBtn.disabled && !!pleasureBtn && !pleasureBtn.disabled);
shockBtn.click();
await t.wait(250);
let req = await t.last('/rest/shock/fire', 'POST');
t.check('shock action payload', !!req && req.body === '{"role":"pain","type":"shock","intensity":30,"duration_ms":1000}' && req.status === 200, req?.body);
t.check('shock toast appears', t.body().includes('Shock sent'), t.body().slice(-250));
await t.wait(650);
warningBtn.click();
await t.wait(250);
req = await t.last('/rest/shock/fire', 'POST');
t.check('warning action payload', !!req && req.body === '{"role":"pain","type":"sound","intensity":0,"duration_ms":300}' && req.status === 200, req?.body);
t.check('warning toast appears', t.body().includes('Warning beep sent'), t.body().slice(-250));
await t.wait(650);
pleasureBtn.click();
await t.wait(250);
req = await t.last('/rest/shock/fire', 'POST');
t.check('pleasure uses maximum global cap', !!req && req.body === '{"role":"pleasure","type":"vibrate","intensity":30,"duration_ms":1000}' && req.status === 200, req?.body);
t.check('pleasure toast appears', t.body().includes('Pleasure sent'), t.body().slice(-250));
await t.wait(650);
const lower = t.buttons().filter((x) => (x.getAttribute('aria-label') || '').includes('Lower punishment level by 10'));
t.check('quick -10 buttons available', lower.length === 1, String(lower.length));
lower[0].click();
await t.wait(150);
lower[0].click();
await t.wait(650);
t.check('punishment level drops to 10 %', t.norm(document.querySelector('#shockmanualintensity')?.innerText) === '10 %', document.querySelector('#shockmanualintensity')?.innerText);
const levelSave = await t.last('/rest/trainerSettings', 'POST');
t.check('punishment level saved', !!levelSave && levelSave.body.includes('"shock_manual_intensity":10'), levelSave?.body);
shockBtn.click();
await t.wait(250);
req = await t.last('/rest/shock/fire', 'POST');
t.check('shock uses current punishment level', !!req && req.body === '{"role":"pain","type":"shock","intensity":10,"duration_ms":1000}', req?.body);
await t.wait(650);
pleasureBtn.click();
await t.wait(250);
req = await t.last('/rest/shock/fire', 'POST');
t.check('pleasure stays at maximum after lowering punishment', !!req && req.body === '{"role":"pleasure","type":"vibrate","intensity":30,"duration_ms":1000}', req?.body);
await t.wait(650);
t.clickText('Stop game');
await t.wait(600);
t.check('manual strip hidden when idle', !document.querySelector('#shockmanualintensity'));
return t.report();
`
	);

	ev(
		'request summary',
		`
const reqs = await t.requests();
const unexpected = reqs.filter((r) => {
  if (r.status < 400) return false;
  if (r.path === '/rest/signIn' && r.status === 401) return false;
  return true;
});
t.check('only the wrong-password 401 was rejected', unexpected.length === 0, unexpected.map((r) => r.method + ' ' + r.path + ' ' + r.status).join(','));
const unauth = reqs.filter((r) => r.path.startsWith('/rest/') && !['/rest/features', '/rest/signIn'].includes(r.path) && !r.auth.startsWith('Bearer '));
t.check('all authenticated calls carried a bearer token', unauth.length === 0, String(unauth.length));
return t.report();
`
	);

	return actions;
}
