// The page of the rankings. One request gives everything, and the hash says what to show: "#sfiii3" is the ranking of
// this game. The names come from the players: they are written as text, never as HTML.

const GAMES = {
	sfiii3: 'Street Fighter III: 3rd Strike', ssf2t: 'Super Street Fighter II Turbo', sfa3: 'Street Fighter Alpha 3',
	kof98: 'The King of Fighters ’98', kof2002: 'The King of Fighters 2002', mvsc: 'Marvel vs. Capcom',
	umk3: 'Ultimate Mortal Kombat 3', cvs2: 'Capcom vs. SNK 2', mvsc2: 'Marvel vs. Capcom 2',
};
// nobody wins there: no ranking
const COOP = {
	ffight: 'Final Fight', mslug3: 'Metal Slug 3', mslugx: 'Metal Slug X', sor: 'Streets of Rage', sor2: 'Streets of Rage 2',
	tmnt: 'Teenage Mutant Ninja Turtles', tmnt2: 'TMNT: Turtles in Time',
};
// the next ones: ES cannot play them online yet
const SOON = [];
const VIEWS = ['rankings', 'play', 'help', 'rules'];
// a new language is one line here, and its file in text/
const LANGUAGES = { en: 'English', de: 'Deutsch', es: 'Español', fr: 'Français' };
// the same ones as in ES (OnlineAvatar.cpp and OnlineProfile.cpp)
const AVATARS = ['ninja', 'boxer', 'karateka', 'punk', 'pirate', 'monk', 'wrestler', 'robot', 'alien', 'skeleton', 'cat', 'knight'];
const COLORS = ['#4f74ee', '#e23b43', '#1fa89a', '#f2b84b', '#8a4fd0', '#5c6275'];
const FRESH = 60_000;

const $ = (id) => document.getElementById(id);
let board = null;
let language = 'en';
let texts = {};
let isSilent = false;

function make(tag, className, ...content) {
	const element = document.createElement(tag);
	if (className)
		element.className = className;
	element.append(...content);
	return element;
}

function link(href, ...content) {
	const element = make('a', 'card', ...content);
	element.href = href;
	return element;
}

const portraitName = (player) => (AVATARS.includes(player.avatar) ? player.avatar : AVATARS[0]);
const colorOf = (player) => COLORS[player.color] ?? COLORS[0];

function picture(name) {
	const image = make('img', 'avatar');
	image.src = `avatars/${name}.png`;
	image.alt = '';
	return image;
}

function portrait(player) {
	const image = picture(portraitName(player));
	image.style.background = colorOf(player);
	return image;
}

const fill = (text, values) => text.replace(/\{(\w+)\}/g, (_, name) => values[name]);
const plural = (key, n) => fill(texts[key][new Intl.PluralRules(language).select(n)] ?? texts[key].other, { n });
const record = (player) => `${plural('wonCount', player.won)}, ${plural('lostCount', player.lost)}`;
const percent = (part) => new Intl.NumberFormat(language, { style: 'percent' }).format(part);
const points = (player) => String(Math.round(player.rating));
const ranked = (count) => plural('ranked', count);

function gameCard([id, name]) {
	const { count, players } = board.games[id];
	const [first] = players;
	const face = make('div', 'portrait');
	const text = make('div', 'text', make('h2', '', name));
	if (first) {
		face.style.background = colorOf(first);
		face.append(picture(portraitName(first)));
		const [before, after] = texts.leader.split('{name}');
		text.append(make('div', '', before, make('strong', '', first.name), fill(after, { points: points(first) })), make('small', '', ranked(count)));
	} else {
		face.append(picture('trophy'));
		text.append(make('div', '', texts.free), make('small', '', texts.tenMatches));
	}
	return link(`#${id}`, face, text);
}

function soonCard(name) {
	const face = make('div', 'portrait', picture('trophy'));
	return make('div', 'card soon', face, make('div', 'text', make('h2', '', name), make('div', '', texts.soon)));
}

function waitingCard([id, name]) {
	const count = board.waiting[id] ?? 0;
	const label = count === 0 ? texts.waitingNone : plural('waiting', count);
	return make('div', 'card waits', make('div', 'text', make('h2', '', name), make('div', count ? 'number' : 'number none', String(count)), make('div', '', label)));
}

function step(player) {
	return make('li', '', portrait(player), make('div', 'step', make('h2', '', player.name), make('div', 'points', points(player)), make('small', '', record(player))));
}

function line(player, index) {
	const played = player.won + player.lost + player.drawn;
	const who = make('div', 'player', portrait(player), make('div', '', make('strong', '', player.name), make('small', '', record(player))));
	const cells = [String(index + 4), who, String(player.won), String(player.lost), percent(player.won / played), points(player)];
	const row = make('tr', '', ...cells.map((cell) => make('td', '', cell)));
	row.firstChild.className = 'place';
	row.lastChild.className = 'points';
	return row;
}

function drawGame(id) {
	const { count, players } = board.games[id];
	$('game').textContent = GAMES[id];
	$('count').textContent = count > players.length ? fill(texts.best, { ranked: ranked(count), n: players.length }) : count ? ranked(count) : '';
	$('podium').replaceChildren(...players.slice(0, 3).map(step));
	$('podium').hidden = count === 0;
	$('players').tBodies[0].replaceChildren(...players.slice(3).map(line));
	$('players').hidden = players.length <= 3;
	$('nobody').hidden = count > 0;
}

function draw() {
	const asked = location.hash.slice(1);
	const isGame = Object.hasOwn(GAMES, asked);
	const view = isGame ? 'game' : VIEWS.includes(asked) ? asked : 'rankings';
	const needsBoard = view === 'game' || view === 'rankings' || view === 'play';
	for (const name of [...VIEWS, 'game'])
		$(`view-${name}`).hidden = name !== view || (needsBoard && !board);
	$('state').textContent = isSilent ? texts.silent : texts.reading;
	$('state').hidden = !needsBoard || Boolean(board);
	for (const item of document.querySelectorAll('nav a')) {
		if (item.hash === (isGame ? '#rankings' : `#${view}`))
			item.setAttribute('aria-current', 'page');
		else
			item.removeAttribute('aria-current');
	}
	const title = isGame ? GAMES[asked] : view === 'rankings' ? texts.title : texts[view];
	document.title = `ES-ONLINE, ${title}`;
	if (!needsBoard || !board)
		return;
	if (isGame)
		drawGame(asked);
	$('games').replaceChildren(...Object.entries(GAMES).map(gameCard), ...SOON.map(soonCard));
	$('waiting').replaceChildren(...Object.entries(GAMES).map(waitingCard));
	$('waiting-coop').replaceChildren(...Object.entries(COOP).map(waitingCard));
}

async function speak(asked) {
	const answer = await fetch(`text/${asked}.json`);
	if (!answer.ok)
		throw new Error(String(answer.status));
	texts = await answer.json();
	language = asked;
	document.documentElement.lang = language;
	for (const element of document.querySelectorAll('[data-text]'))
		element.textContent = texts[element.dataset.text];
	$('language').value = language;
	$('language').setAttribute('aria-label', texts.language);
	$('podium').setAttribute('aria-label', texts.podium);
}

// some browsers refuse to keep anything
function remembered(chosen) {
	try {
		if (chosen)
			localStorage.setItem('language', chosen);
		return localStorage.getItem('language');
	} catch {
		return null;
	}
}

// the one of the address (?lang=fr), the one chosen here before, then those of the browser
function firstLanguage() {
	const wanted = [new URLSearchParams(location.search).get('lang'), remembered(), ...navigator.languages];
	return wanted.map((code) => code?.slice(0, 2).toLowerCase()).find((code) => Object.hasOwn(LANGUAGES, code)) ?? 'en';
}

// just after a new version, its files are not everywhere yet
async function firstWords() {
	for (;;) {
		for (const code of new Set([firstLanguage(), 'en'])) {
			try {
				return await speak(code);
			} catch {
				// the next one
			}
		}
		await new Promise((resolve) => setTimeout(resolve, 3000));
	}
}

async function read() {
	try {
		const answer = await fetch('v1/board');
		if (!answer.ok)
			throw new Error(String(answer.status));
		board = await answer.json();
		isSilent = false;
	} catch {
		// what was read before stays
		isSilent = true;
	}
	draw();
}

function openMenu(isOpen) {
	$('menu').classList.toggle('open', isOpen);
	$('open').setAttribute('aria-expanded', String(isOpen));
}

$('open').addEventListener('click', () => openMenu(!$('menu').classList.contains('open')));
addEventListener('hashchange', () => {
	openMenu(false);
	draw();
	scrollTo(0, 0);
});
$('language').append(...Object.entries(LANGUAGES).map(([code, name]) => new Option(name, code)));
$('language').addEventListener('change', async () => {
	const chosen = $('language').value;
	try {
		await speak(chosen);
		remembered(chosen);
	} catch {
		$('language').value = language;
	}
	draw();
});
// nobody needs the news of a page that is hidden
setInterval(() => document.hidden || read(), FRESH);
await firstWords();
draw();
read();
