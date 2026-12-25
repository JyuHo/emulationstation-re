// The page of the rankings. One request gives everything, and the hash says what to show: "#sfiii3" is the ranking of
// this game. The names come from the players: they are written as text, never as HTML.

const GAMES = { sfiii3: 'Street Fighter III: 3rd Strike', ssf2t: 'Super Street Fighter II Turbo', kof98: 'The King of Fighters ’98' };
const VIEWS = ['classements', 'jouer', 'aide', 'regles'];
// the same ones as in ES (OnlineAvatar.cpp and OnlineProfile.cpp)
const AVATARS = ['ninja', 'boxer', 'karateka', 'punk', 'pirate', 'monk', 'wrestler', 'robot', 'alien', 'skeleton', 'cat', 'knight'];
const COLORS = ['#4f74ee', '#e23b43', '#1fa89a', '#f2b84b', '#8a4fd0', '#5c6275'];
const FRESH = 60_000;

const $ = (id) => document.getElementById(id);
let board = null;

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

const plural = (count, one, many) => `${count} ${count > 1 ? many : one}`;
const record = (player) => `${plural(player.won, 'gagné', 'gagnés')}, ${plural(player.lost, 'perdu', 'perdus')}`;
const points = (player) => String(Math.round(player.rating));
const ranked = (count) => plural(count, 'joueur classé', 'joueurs classés');

function gameCard([id, name]) {
	const { count, players } = board.games[id];
	const [first] = players;
	const face = make('div', 'portrait');
	const text = make('div', 'text', make('h2', '', name));
	if (first) {
		face.style.background = colorOf(first);
		face.append(picture(portraitName(first)));
		text.append(make('div', '', 'En tête : ', make('strong', '', first.name), `, ${points(first)} points`), make('small', '', ranked(count)));
	} else {
		face.append(picture('trophy'));
		text.append(make('div', '', 'La première place est libre'), make('small', '', 'Il faut dix matchs pour être classé'));
	}
	return link(`#${id}`, face, text);
}

function waitingCard([id, name]) {
	const count = board.waiting[id] ?? 0;
	const label = count === 0 ? 'personne pour l’instant' : plural(count, 'joueur en attente', 'joueurs en attente').replace(/^\d+ /, '');
	return make('div', 'card', make('div', 'text', make('h2', '', name), make('div', count ? 'number' : 'number none', String(count)), make('div', '', label)));
}

function step(player) {
	return make('li', '', portrait(player), make('div', 'step', make('h2', '', player.name), make('div', 'points', points(player)), make('small', '', record(player))));
}

function line(player, index) {
	const played = player.won + player.lost + player.drawn;
	const who = make('div', 'player', portrait(player), make('div', '', make('strong', '', player.name), make('small', '', record(player))));
	const cells = [String(index + 4), who, String(player.won), String(player.lost), `${Math.round((100 * player.won) / played)} %`, points(player)];
	const row = make('tr', '', ...cells.map((cell) => make('td', '', cell)));
	row.firstChild.className = 'place';
	row.lastChild.className = 'points';
	return row;
}

function drawGame(id) {
	const { count, players } = board.games[id];
	$('game').textContent = GAMES[id];
	$('count').textContent = count > players.length ? `${ranked(count)}, les ${players.length} premiers` : count ? ranked(count) : '';
	$('podium').replaceChildren(...players.slice(0, 3).map(step));
	$('podium').hidden = count === 0;
	$('players').tBodies[0].replaceChildren(...players.slice(3).map(line));
	$('players').hidden = players.length <= 3;
	$('nobody').hidden = count > 0;
}

function draw() {
	const asked = location.hash.slice(1);
	const isGame = Object.hasOwn(GAMES, asked);
	const view = isGame ? 'game' : VIEWS.includes(asked) ? asked : 'classements';
	const needsBoard = view === 'game' || view === 'classements' || view === 'jouer';
	for (const name of [...VIEWS, 'game'])
		$(`view-${name}`).hidden = name !== view || (needsBoard && !board);
	$('state').hidden = !needsBoard || Boolean(board);
	for (const item of document.querySelectorAll('nav a')) {
		if (item.hash === (isGame ? '#classements' : `#${view}`))
			item.setAttribute('aria-current', 'page');
		else
			item.removeAttribute('aria-current');
	}
	const title = isGame ? GAMES[asked] : view === 'classements' ? 'les classements' : document.querySelector(`#view-${view} h1`).textContent;
	document.title = `ES-ONLINE, ${title}`;
	if (!needsBoard || !board)
		return;
	if (isGame)
		drawGame(asked);
	$('games').replaceChildren(...Object.entries(GAMES).map(gameCard));
	$('waiting').replaceChildren(...Object.entries(GAMES).map(waitingCard));
}

async function read() {
	try {
		const answer = await fetch('v1/board');
		if (!answer.ok)
			throw new Error(String(answer.status));
		board = await answer.json();
	} catch {
		// what was read before stays
		$('state').textContent = 'Le serveur ne répond pas. Nouvel essai dans une minute.';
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
// nobody needs the news of a page that is hidden
setInterval(() => document.hidden || read(), FRESH);
draw();
read();
