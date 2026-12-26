'use strict';

const byId = id => document.getElementById(id);
const storageKey = 'tt-server-token';
const pollInterval = 10000;
let access = null;          // {token, xuid, gamertag}
let currentTab = 'friends';
let boards = [];

function show(text) { byId('message').textContent = text; }

async function send(method, path, body, isRetry = false) {
  const headers = {};
  if (access) headers.Authorization = 'Bearer ' + access.token;
  let response;
  try {
    response = await fetch('/api/v1/' + path, {method, headers, body: body && JSON.stringify(body)});
  } catch {
    throw new Error('The server does not answer.');
  }
  const result = await response.json();
  if (response.status === 401 && access && !isRetry && await renew()) return send(method, path, body, true);
  if (!response.ok) throw new Error(result.message);
  return result;
}

function getStored() { return localStorage.getItem(storageKey); }

async function renew() {
  const stored = getStored();
  access = null;
  if (!stored) { showEntry(); return false; }
  try {
    const result = await send('POST', 'token', {refresh_token: stored});
    access = {token: result.access_token, xuid: result.xuid, gamertag: result.gamertag};
    return true;
  } catch (error) {
    localStorage.removeItem(storageKey);
    showEntry();
    show(error.message);
    return false;
  }
}

function make(tag, text, className) {
  const element = document.createElement(tag);
  if (text !== undefined) element.textContent = text;
  if (className) element.className = className;
  return element;
}

function makeButton(text, action, className) {
  const button = make('button', text, className);
  button.type = 'button';
  button.addEventListener('click', async () => {
    button.disabled = true;
    await attempt(action);
    button.disabled = false;
  });
  return button;
}

async function attempt(action) {
  try {
    show('');
    await action();
  } catch (error) {
    show(error.message);
  }
}

function fill(list, items, emptyText) {
  list.replaceChildren(...(items.length ? items : [make('li', emptyText, 'empty')]));
}

// One line for a player with everything that can be done with him.
function makePlayer(player, canInvite) {
  const item = make('li');
  const who = make('div', undefined, 'who');
  who.append(make('strong', player.gamertag));
  const notes = {
    friend: player.is_online ? player.presence : 'Offline',
    asked: 'Has not answered yet',
    is_asking: 'Wants to be your friend',
    none: player.gamerscore + ' G',
  };
  who.append(make('small', notes[player.friend]));
  item.append(who);
  const act = (text, method, path, body, done, className) => item.append(makeButton(text, async () => {
    await send(method, path, body);
    await refresh();
    show(done);
  }, className));
  const {xuid, gamertag} = player;
  if (player.is_joinable) act('Join', 'POST', `friends/${xuid}/join`, {}, 'The game is joining ' + gamertag + '.', 'main');
  if (canInvite && player.friend === 'friend' && player.is_online) {
    act('Invite', 'POST', 'invites', {xuid}, gamertag + ' is invited.', 'main');
  }
  if (player.friend === 'is_asking') act('Accept', 'POST', 'friends', {xuid}, gamertag + ' is your friend now.', 'main');
  if (player.friend === 'none') act('Add friend', 'POST', 'friends', {xuid}, gamertag + ' has been asked.');
  item.append(makeButton('Card', () => showCard(xuid)));
  if (player.friend !== 'none') {
    const text = {friend: 'Remove', asked: 'Take back', is_asking: 'Decline'}[player.friend];
    act(text, 'DELETE', 'friends/' + xuid, undefined, '');
  }
  act(player.is_muted ? 'Unmute' : 'Mute', player.is_muted ? 'DELETE' : 'POST', 'muted/' + xuid,
      player.is_muted ? undefined : {}, gamertag + (player.is_muted ? ' can be heard again.' : ' is muted.'));
  return item;
}

const tabs = {
  async friends() {
    const [{friends, can_invite: canInvite}, {invites}] =
        await Promise.all([send('GET', 'friends'), send('GET', 'invites')]);
    fill(byId('friend-list'), friends.map(player => makePlayer(player, canInvite)),
         'Nobody yet. Add somebody by gamertag.');
    byId('invites').replaceChildren(...(invites.length ? [make('h2', 'Invitations')] : []),
        ...invites.map(invite => {
          const item = make('div', undefined, 'choices');
          item.append(make('span', invite.gamertag + ' invites you to a match'),
              makeButton('Accept', async () => {
                await send('POST', `invites/${invite.id}/accept`, {});
                await refresh();
                show('The game is joining ' + invite.gamertag + '.');
              }),
              makeButton('Decline', async () => {
                await send('DELETE', 'invites/' + invite.id);
                await refresh();
              }));
          return item;
        }));
  },
  async recent() {
    const [{players}, muted] = await Promise.all([send('GET', 'recent'), send('GET', 'muted')]);
    fill(byId('recent-list'), players.map(player => makePlayer(player, false)),
         'You have not played with anybody yet.');
    fill(byId('muted-list'), muted.players.map(player => {
      const item = make('li');
      item.append(make('strong', player.gamertag, 'who'), makeButton('Unmute', async () => {
        await send('DELETE', 'muted/' + player.xuid);
        await refresh();
      }));
      return item;
    }), 'Nobody');
  },
  async leaderboards() {
    if (!boards.length) {
      ({boards} = await send('GET', 'leaderboards'));
      byId('board').replaceChildren(...boards.map(board => {
        const option = make('option', board.name + {week: ', this week', year: ', this year', forever: ''}[board.period]);
        option.value = board.id;
        return option;
      }));
    }
    const range = {top: '', me: '&around=' + access.xuid, friends: '&friends=1'}[byId('range').value];
    const board = await send('GET', `leaderboards/${byId('board').value}?count=50${range}`);
    byId('rating-name').textContent =
        boards.find(entry => entry.id === board.id).is_skill ? 'Skill' : 'Result';
    byId('rows').replaceChildren(...board.rows.map(row => {
      const line = make('tr', undefined, row.xuid === access.xuid ? 'self' : '');
      line.append(make('td', row.rank), make('td', row.gamertag), make('td', row.rating));
      return line;
    }));
    byId('board-note').textContent = (board.rows.length ? '' : 'Nobody is here yet. ') +
        (board.ends ? 'Starts anew on ' + new Date(board.ends * 1000).toLocaleDateString() + '.' : '');
  },
  async achievements() { await fillCard(access.xuid); },
  async account() {},
};

async function fillCard(xuid) {
  const [player, {achievements}] =
      await Promise.all([send('GET', 'players/' + xuid), send('GET', `players/${xuid}/achievements`)]);
  byId('card-name').textContent = player.gamertag;
  byId('card-text').textContent = [
    player.gamerscore + ' gamerscore',
    ...player.skills.filter(skill => skill.games).map(skill => `${skill.name}: ${skill.level}`),
    'member since ' + new Date(player.member_since * 1000).toLocaleDateString(),
  ].join(', ');
  byId('achievement-list').replaceChildren(...achievements.map(entry => {
    const item = make('li', undefined, entry.achieved ? '' : 'locked');
    const when = entry.achieved ? new Date(entry.achieved * 1000).toLocaleDateString() : 'not yet';
    item.append(make('span', entry.name), make('span', `${entry.gamerscore} G, ${when}`));
    return item;
  }));
}

async function showCard(xuid) {
  selectTab('achievements');
  await fillCard(xuid);
}

function selectTab(name) {
  currentTab = name;
  for (const button of byId('tabs').children) {
    if (button.dataset.tab === name) button.setAttribute('aria-current', 'page');
    else button.removeAttribute('aria-current');
    byId(button.dataset.tab).hidden = button.dataset.tab !== name;
  }
}

async function refresh() { if (access) await tabs[currentTab](); }

function showEntry() {
  byId('entry').hidden = false;
  byId('guide').hidden = true;
  byId('sign-out').hidden = true;
}

async function showGuide(tab) {
  byId('entry').hidden = true;
  byId('guide').hidden = false;
  byId('sign-out').hidden = false;
  byId('server-state').textContent = access.gamertag;
  byId('password').elements.username.value = access.gamertag;
  selectTab(tab in tabs ? tab : 'friends');
  await refresh();
}

function onSubmit(id, action) {
  byId(id).addEventListener('submit', event => {
    event.preventDefault();
    const form = event.target;
    const button = form.querySelector('button');
    button.disabled = true;
    attempt(async () => {
      await action(Object.fromEntries(new FormData(form)));
      form.reset();
    }).finally(() => { button.disabled = false; });
  });
}

async function enter(path, values) {
  const result = await send('POST', path, values);
  localStorage.setItem(storageKey, result.refresh_token);
  if (await renew()) await showGuide('friends');
}

async function start() {
  onSubmit('sign-in', values => enter('sign-in', values));
  onSubmit('sign-up', values => enter('accounts', values));
  onSubmit('add-friend', async values => {
    await send('POST', 'friends', values);
    await refresh();
    show(values.gamertag + ' has been asked.');
  });
  onSubmit('password', async values => {
    const result = await send('POST', 'password', values);
    localStorage.setItem(storageKey, result.refresh_token);
    await renew();
    show('The password is changed.');
  });
  onSubmit('delete', async values => {
    if (!confirm('Delete this account and all of its results for good?')) return;
    await send('POST', 'delete-account', values);
    localStorage.removeItem(storageKey);
    access = null;
    showEntry();
    show('The account is deleted.');
  });
  byId('sign-out').addEventListener('click', () => attempt(async () => {
    const stored = getStored();
    localStorage.removeItem(storageKey);
    access = null;
    showEntry();
    if (stored) await send('POST', 'sign-out', {refresh_token: stored});
  }));
  byId('tabs').addEventListener('click', event => {
    const {tab} = event.target.dataset;
    if (tab) { selectTab(tab); attempt(refresh); }
  });
  for (const id of ['board', 'range']) byId(id).addEventListener('change', () => attempt(refresh));
  setInterval(() => {
    if (!document.hidden && currentTab === 'friends') refresh().catch(error => show(error.message));
  }, pollInterval);

  const info = await send('GET', 'info');
  byId('server-name').textContent = info.name;
  document.title = info.name;
  byId('server-state').textContent = `${info.players_online} online`;
  byId('sign-up').hidden = info.signup === 'closed';
  byId('signup-code').hidden = info.signup !== 'code';

  // The game opens the page with a code that signs in once: #code=...&tab=...&player=...
  const wanted = new URLSearchParams(location.hash.slice(1));
  history.replaceState(null, '', location.pathname);
  if (wanted.has('code')) {
    try {
      const result = await send('POST', 'page-token', {code: wanted.get('code')});
      access = {token: result.access_token, xuid: result.xuid, gamertag: result.gamertag};
    } catch { /* an old link: use what is stored */ }
  }
  if (!access && getStored()) await renew();
  if (!access) return showEntry();
  await showGuide(wanted.get('tab') || 'friends');
  if (wanted.has('player')) await showCard(wanted.get('player'));
}

attempt(start);
