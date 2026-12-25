// ZenPic: rețeaua cu poze (server: pics.lua, cameră: camera.lua)
(() => {
  const $ = i => document.getElementById(i), ui = (a, ...r) => { if (window.mta) mta.triggerEvent('zx:picUi', a, ...r.map(x => String(x ?? ''))); else demo(a, ...r); };
  const esc = s => String(s ?? '').replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c])), arr = a => Array.isArray(a) ? a : a ? Object.values(a) : [];
  const ago = t => { const s = Math.max(0, Date.now() / 1000 - t); return s < 60 ? 'acum' : s < 3600 ? Math.floor(s / 60) + ' min' : s < 86400 ? Math.floor(s / 3600) + ' h' : Math.floor(s / 86400) + ' z'; };
  const I = (d, f) => `<svg viewBox="0 0 24 24" fill="${f ? 'currentColor' : 'none'}" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">${d}</svg>`;
  const ic = {
    home: '<path d="M4 11 12 4l8 7v8.500a.5.5 0 0 1-.5.5H15v-5.500H9V20H4.500a.5.5 0 0 1-.5-.5z"/>', search: '<circle cx="11" cy="11" r="6.500"/><path d="m20 20-4.200-4.200"/>', plus: '<path d="M12 5v14M5 12h14"/>',
    bell: '<path d="M6 16V11a6 6 0 0 1 12 0v5l1.500 2h-15zM10 21h4"/>', me: '<circle cx="12" cy="8.500" r="3.800"/><path d="M4.500 20c1.200-4 4.200-5.500 7.500-5.500s6.300 1.500 7.500 5.500"/>',
    heart: '<path d="M12 20S4 15.200 4 9.300C4 6.800 5.900 5 8.200 5c1.600 0 3 .9 3.800 2.300C12.800 5.900 14.200 5 15.800 5 18.100 5 20 6.800 20 9.300 20 15.200 12 20 12 20z"/>', talk: '<path d="M12 4.500c4.700 0 8.500 3 8.500 7s-3.800 7-8.500 7c-.9 0-1.800-.1-2.600-.3L5 20l.9-3.300C4.400 15.400 3.500 13.500 3.500 11.500c0-4 3.800-7 8.500-7z"/>',
    dots: '<circle cx="5.500" cy="12" r="1.200"/><circle cx="12" cy="12" r="1.200"/><circle cx="18.500" cy="12" r="1.200"/>', back: '<path d="m14.500 5-7 7 7 7"/>', x: '<path d="M6 6l12 12M18 6 6 18"/>', cam: '<path d="M4 8h3l1.500-2.500h7L17 8h3v11H4z"/><circle cx="12" cy="13" r="3.500"/>',
  };
  const F = { normal: ['Normal', ''], cald: ['Cald', 'sepia(.28) saturate(1.35) brightness(1.04)'], rece: ['Rece', 'hue-rotate(-12deg) saturate(1.1) brightness(1.02) contrast(1.05)'], bw: ['Alb-negru', 'grayscale(1) contrast(1.15)'], vintage: ['Vintage', 'sepia(.5) contrast(.92) brightness(1.06)'], neon: ['Neon', 'saturate(1.8) contrast(1.12) hue-rotate(8deg)'], contrast: ['Contrast', 'contrast(1.32) saturate(1.1)'] };
  const css = f => (F[f] || F.normal)[1];

  // pozele vin pe rând din Lua; până atunci se vede un fundal gol
  const IMG = {}, WANT = {}; let ask = [], askT;
  const pic = (id, ts, f, cls) => { if (IMG[id] === undefined && !WANT[id]) { WANT[id] = 1; ask.push(id + '_' + (ts || 0)); clearTimeout(askT); askT = setTimeout(() => { ui('img', ask.join(',')); ask = []; }, 30); } return `<img class="${cls || ''}" data-img="${id}" style="filter:${css(f)}" ${IMG[id] ? `src="${IMG[id]}"` : ''} alt="">`; };
  const av = (p, cls) => `<div class="pav ${cls || ''}">${p.avatar ? pic(p.avatar, 0) : esc((p.name || '?')[0].toUpperCase())}</div>`;

  let tab = 'home', mode = 'all', feed = [], stories = [], me = { uid: 0, avatar: 0 }, badge = 0, prof = null, notes = null, found = null, stack = [], single = null, seen = {}, busy = false;
  const root = $('v-pics');
  root.innerHTML = `<div class="ptop" id="pTop"></div><div class="pbody" id="pBody"></div>
    <div class="ptabs" id="pTabs"></div>
    <div class="sheet" id="pSheet"><div class="grab"></div><div class="sh" id="pShT"></div><div class="sl" id="pShL"></div><div class="sc" id="pShC"></div></div>
    <div class="story" id="pStory"></div><div class="pedit" id="pEdit"></div>`;

  const card = p => `<article class="pc" data-post="${p.id}"><header data-user="${p.uid}">${av(p)}<div><b>${esc(p.name)}</b>${p.zone ? `<span>${esc(p.zone)}</span>` : ''}</div>${p.del ? `<i class="dots" data-more="${p.id}">${I(ic.dots, 1)}</i>` : ''}</header>
    <div class="ph" data-ph="${p.id}">${pic(p.id, p.ts, p.filter)}<div class="burst">${I(ic.heart, 1)}</div></div>
    <div class="pa"><i class="${p.liked ? 'on' : ''}" data-plike="${p.id}">${I(ic.heart, p.liked)}</i><i data-com="${p.id}">${I(ic.talk)}</i></div>
    <div class="pi"><b class="lk">${p.likes === 1 ? '1 apreciere' : p.likes + ' aprecieri'}</b>${p.caption ? `<p><b>${esc(p.name)}</b> ${esc(p.caption)}</p>` : ''}
    ${p.comments ? `<span data-com="${p.id}">${p.comments === 1 ? 'Vezi comentariul' : 'Vezi toate cele ' + p.comments + ' comentarii'}</span>` : ''}<time>${ago(p.ts)}</time></div></article>`;
  const grid = l => `<div class="pgrid">${l.map(p => `<div data-open="${p.id}">${pic(p.id, p.ts, p.filter)}</div>`).join('')}</div>`;
  const wait = '<div class="empty">Se încarcă…</div>';

  function draw(keep) {
    const b = $('pBody'), y = keep ? b.scrollTop : 0;
    $('pTabs').innerHTML = [['home', ic.home], ['search', ic.search], ['new', ic.plus], ['notes', ic.bell], ['me', ic.me]].map(t => `<div class="${t[0] === tab ? 'on' : ''} ${t[0] === 'new' ? 'nw' : ''}" data-ptab="${t[0]}">${I(t[1], t[0] === tab && t[0] !== 'search')}${t[0] === 'notes' && badge ? `<u>${badge > 9 ? '9+' : badge}</u>` : ''}</div>`).join('');
    if (single) { $('pTop').innerHTML = `<span class="pb" data-pback>${I(ic.back)}</span><b>Postare</b><span class="pb"></span>`; b.innerHTML = card(single); return; }
    if (tab === 'home') {
      $('pTop').innerHTML = `<b class="logo">ZenPic</b><div class="pseg"><div class="${mode === 'all' ? 'on' : ''}" data-mode="all">Toate</div><div class="${mode === 'follow' ? 'on' : ''}" data-mode="follow">Urmăriți</div></div>`;
      const mine = stories.find(s => s.mine);
      b.innerHTML = `<div class="sts"><div data-${mine ? 'story' : 'ptab'}="${mine ? stories.indexOf(mine) : 'new'}">${av({ name: 'Tu', avatar: me.avatar }, mine ? 'ring' : 'addst')}<span>Povestea ta</span></div>${stories.map((s, i) => s.mine ? '' : `<div data-story="${i}">${av(s, seen[s.items[s.items.length - 1].id] ? 'ring old' : 'ring')}<span>${esc(s.name)}</span></div>`).join('')}</div>` +
        (feed.length ? feed.map(card).join('') : `<div class="empty">${mode === 'follow' ? 'Nu urmărești pe nimeni încă.<br>Caută jucători din lupă.' : 'Nicio poză încă. Fă-o tu pe prima!'}</div>`);
    } else if (tab === 'search') {
      $('pTop').innerHTML = `<div class="search" style="margin:0;flex:1">${I(ic.search)}<input id="pQ" maxlength="24" placeholder="Caută un jucător"></div>`;
      $('pQ').oninput = () => { clearTimeout(qT); qT = setTimeout(() => ui('search', $('pQ').value.trim()), 250); };
      drawFound();
    } else if (tab === 'notes') {
      $('pTop').innerHTML = '<b class="big">Notificări</b>';
      b.innerHTML = !notes ? wait : notes.map(n => `<div class="pn ${n.new ? 'nw' : ''}" data-${n.kind === 'follow' ? 'user' : 'open'}="${n.kind === 'follow' ? n.uid : n.post}">${av(n)}<p><b>${esc(n.name)}</b> <span>${n.kind === 'like' ? 'ți-a apreciat poza' : n.kind === 'follow' ? 'a început să te urmărească' : 'ți-a comentat la poză'}</span> <time>${ago(n.ts)}</time></p></div>`).join('') || '<div class="empty">Nicio notificare încă.</div>';
    } else {
      const P = prof;
      $('pTop').innerHTML = `${stack.length ? `<span class="pb" data-pback>${I(ic.back)}</span>` : '<span class="pb"></span>'}<b>${P ? esc(P.name) : ''}</b><span class="pb"></span>`;
      b.innerHTML = !P ? wait : `<div class="pp">${av(P, 'xl')}<div class="pst"><div><b>${P.posts.length}</b><span>poze</span></div><div><b>${P.followers}</b><span>urmăritori</span></div><div><b>${P.following}</b><span>urmăriți</span></div></div></div>
        <div class="pbio">${esc(P.bio) || (P.mine ? '<i>Nu ai scris nimic despre tine.</i>' : '')}</div>
        <div class="pbt">${P.mine ? '<button data-bio>Editează descrierea</button><button class="go" data-ptab="new">Poză nouă</button>' : `<button class="${P.followed ? '' : 'go'}" data-follow="${P.uid}">${P.followed ? 'Nu mai urmări' : 'Urmărește'}</button>`}</div>` + (P.posts.length ? grid(P.posts) : '<div class="empty">Nicio poză încă.</div>');
    }
    b.scrollTop = y;
  }
  let qT;
  function drawFound() {
    const q = $('pQ') && $('pQ').value.trim(), f = found;
    $('pBody').innerHTML = !f ? wait : q ? f.users.map(u => `<div class="pn" data-user="${u.uid}">${av(u)}<p><b>${esc(u.name)}</b><br><time style="margin:0">${u.followers} urmăritori</time></p></div>`).join('') || '<div class="empty">Nu am găsit pe nimeni.</div>' : f.posts.length ? grid(f.posts) : '<div class="empty">Aici apar cele mai apreciate poze.</div>';
  }
  function go(t, uid) {
    closeSheet(); single = null;
    if (t === 'new') return ui('camera');
    tab = t; if (!uid) stack = [];
    if (t === 'home') ui('feed', mode); if (t === 'search') { found = null; ui('search', ''); } if (t === 'notes') { notes = null; badge = 0; ui('notes'); } if (t === 'me') { prof = null; ui('profile', uid || ''); }
    draw();
  }
  const every = id => [...feed, ...(prof ? prof.posts : []), ...(found ? found.posts : []), ...(single ? [single] : [])].filter(p => p.id === id);
  function openPost(id) { const p = every(id)[0]; if (p) { stack.push([tab, prof && tab === 'me' ? prof.uid : null, $('pBody').scrollTop]); single = p; draw(); } else { stack.push([tab]); ui('post', id); } }

  // foaia de jos: comentarii, opțiuni, descriere
  function sheet(title, html, foot) { $('pShT').textContent = title; $('pShL').innerHTML = html; $('pShC').innerHTML = foot || ''; $('pShC').style.display = foot ? 'flex' : 'none'; $('pSheet').classList.add('on'); }
  function closeSheet() { $('pSheet').classList.remove('on'); comFor = null; }
  let comFor = null;
  function openCom(id) { sheet('Comentarii', wait, '<input id="pCom" maxlength="150" placeholder="Scrie un comentariu"><button id="pComGo">Trimite</button>'); comFor = id; ui('comments', id);
    const s = () => { const t = $('pCom').value.trim(); if (t) { ui('comment', id, t); $('pCom').value = ''; } }; $('pComGo').onclick = s; $('pCom').onkeydown = e => { if (e.key === 'Enter') s(); }; }

  // povești
  let st = null, stT;
  function playStory(i, k) {
    clearTimeout(stT);
    const s = stories[i]; if (!s) { st = null; $('pStory').classList.remove('on'); return draw(true); }
    if (k >= s.items.length) return playStory(i + 1, 0); if (k < 0) return playStory(Math.max(0, i - 1), 0);
    st = [i, k]; const x = s.items[k]; seen[x.id] = 1;
    $('pStory').innerHTML = `${pic(x.id, x.ts, x.filter)}<div class="sbars">${s.items.map((_, n) => `<i><em class="${n < k ? 'full' : n === k ? 'run' : ''}"></em></i>`).join('')}</div><header>${av(s)}<b>${esc(s.name)}</b><time>${ago(x.ts)}</time>${s.mine ? '<button data-sdel>Șterge</button>' : ''}<i data-sx>${I(ic.x)}</i></header>${x.caption ? `<p>${esc(x.caption)}</p>` : ''}<div class="sp" data-sgo="-1"></div><div class="sn" data-sgo="1"></div>`;
    $('pStory').classList.add('on'); stT = setTimeout(() => playStory(i, k + 1), 5000);
  }

  // editorul pozei făcute cu camera
  let ed = null;
  function edit(src) {
    ed = { src, filter: 'normal', story: false, zone: true };
    $('pEdit').innerHTML = `<div class="ptop"><span class="pb" data-edx>${I(ic.x)}</span><b>Poză nouă</b><span class="pb"></span></div><div class="el"><img class="main" id="edImg" src="${src}"><div class="flt">${Object.keys(F).map(f => `<div data-flt="${f}" class="${f === 'normal' ? 'on' : ''}"><img src="${src}" style="filter:${css(f)}"><span>${F[f][0]}</span></div>`).join('')}</div>
      <textarea id="edCap" maxlength="180" rows="2" placeholder="Scrie ceva despre poză"></textarea>
      <div class="ios"><div data-ed="zone"><span>Arată locul</span><div class="sw on"></div></div><div data-ed="story"><span>Doar poveste, 24 de ore</span><div class="sw"></div></div></div>
      <button class="go" id="edGo">Postează</button><button class="re" data-ptab="new">Fă alta</button></div>`;
    $('pEdit').classList.add('on');
    $('edGo').onclick = () => { ui('share', JSON.stringify({ caption: $('edCap').value.trim(), filter: ed.filter, story: ed.story, zone: ed.zone })); $('edGo').textContent = 'Se trimite…'; $('edGo').disabled = true; setTimeout(() => $('pEdit').classList.remove('on'), 900); };
  }

  let lastTap = [0, 0];
  root.addEventListener('click', e => {
    const q = s => e.target.closest(s); let t;
    if (st) { if (q('[data-sx]')) return playStory(-1); if (q('[data-sdel]')) { const id = stories[st[0]].items[st[1]].id; playStory(-1); return ui('delete', id); } if ((t = q('[data-sgo]'))) return playStory(st[0], st[1] + +t.dataset.sgo); return; }
    if ((t = q('[data-flt]'))) { ed.filter = t.dataset.flt; $('edImg').style.filter = css(ed.filter); root.querySelectorAll('[data-flt]').forEach(x => x.classList.toggle('on', x === t)); return; }
    if ((t = q('[data-ed]'))) { const k = t.dataset.ed; ed[k] = !ed[k]; t.querySelector('.sw').classList.toggle('on', ed[k]); return; }
    if (q('[data-edx]')) { ui('discard'); return $('pEdit').classList.remove('on'); }
    if ((t = q('[data-more]'))) { const p = every(+t.dataset.more)[0]; return sheet('Opțiuni', `<div class="ios">${p.mine ? `<div data-avatar="${p.id}"><span>Pune ca poză de profil</span></div>` : ''}<div class="red" data-pdelete="${p.id}"><span>Șterge poza</span></div></div>`); }
    if ((t = q('[data-avatar]'))) { closeSheet(); return ui('avatar', t.dataset.avatar); }
    if ((t = q('[data-pdelete]'))) { if (!t.classList.contains('sure')) { t.classList.add('sure'); t.firstChild.textContent = 'Apasă încă o dată ca să ștergi'; return; } closeSheet(); return ui('delete', t.dataset.pdelete); }
    if ((t = q('[data-uncom]'))) return ui('uncomment', t.dataset.uncom);
    if ((t = q('[data-plike]'))) return like(+t.dataset.plike);
    if ((t = q('[data-com]'))) return openCom(+t.dataset.com);
    if ((t = q('[data-ph]'))) { const id = +t.dataset.ph, n = Date.now(); if (lastTap[0] === id && n - lastTap[1] < 350) { t.classList.remove('boom'); void t.offsetWidth; t.classList.add('boom'); if (!every(id)[0].liked) like(id); lastTap = [0, 0]; } else lastTap = [id, n]; return; }
    if ((t = q('[data-story]'))) return playStory(+t.dataset.story, 0);
    if ((t = q('[data-open]'))) return openPost(+t.dataset.open);
    if ((t = q('[data-follow]'))) return ui('follow', t.dataset.follow);
    if (q('[data-bio]')) { sheet('Descrierea ta', '', '<input id="pBio" maxlength="100" placeholder="Scrie ceva despre tine"><button id="pBioGo">Salvează</button>'); $('pBio').value = prof.bio; $('pBioGo').onclick = () => { ui('bio', $('pBio').value.trim()); closeSheet(); }; return; }
    if ((t = q('[data-mode]'))) { mode = t.dataset.mode; feed = []; ui('feed', mode); return draw(); }
    if (q('[data-pback]')) { const s = stack.pop(); if (single) { single = null; closeSheet(); return draw(); } if (s && s[0] !== 'me') return go(s[0]); prof = null; ui('profile', s && s[1] || ''); return draw(); }
    if ((t = q('[data-user]'))) { const s = [single ? 'me' : tab, prof ? prof.uid : null], old = stack; go('me', t.dataset.user); stack = old; stack.push(s[0] === 'me' && !s[1] ? ['home'] : s); return draw(); }
    if ((t = q('[data-ptab]'))) { $('pEdit').classList.remove('on'); return go(t.dataset.ptab); }
    if (!q('.sheet')) closeSheet();
  });
  $('pSheet').querySelector('.grab').onclick = closeSheet;
  $('pBody').addEventListener('scroll', () => { const b = $('pBody'); if (tab === 'home' && !single && !busy && feed.length >= 12 && b.scrollTop + b.clientHeight > b.scrollHeight - 300) { busy = true; ui('feed', mode, feed[feed.length - 1].id); } });
  function setLike(d) { every(d.id).forEach(p => { p.likes = d.likes; p.liked = d.liked; }); root.querySelectorAll(`[data-post="${d.id}"]`).forEach(c => { const h = c.querySelector('[data-plike]'); h.className = d.liked ? 'on' : ''; h.innerHTML = I(ic.heart, d.liked); c.querySelector('.lk').textContent = d.likes === 1 ? '1 apreciere' : d.likes + ' aprecieri'; }); }
  function like(id) { const p = every(id)[0]; if (!p) return; setLike({ id, liked: !p.liked, likes: p.likes + (p.liked ? -1 : 1) }); ui('like', id); }
  const homeBadge = () => { const a = document.querySelector('.app[data-app=pics]'); if (!a) return; a.querySelectorAll('.bd').forEach(x => x.remove()); if (badge) a.insertAdjacentHTML('beforeend', `<i class="bd" style="font-style:normal">${badge}</i>`); };

  window.pic = {
    show() { if (!$('pEdit').classList.contains('on')) go('home'); },
    edit,
    img(id, src) { IMG[id] = src; root.querySelectorAll(`[data-img="${id}"]`).forEach(i => { if (src) i.src = src; }); },
    on(kind, d) {
      if (kind === 'feed') { stories = arr(d.stories); stories.forEach(s => s.items = arr(s.items)); me = d.me; badge = d.badge; if (d.mode !== mode) return; const l = arr(d.posts); feed = d.more ? feed.concat(l) : l; busy = d.more && !l.length; if (tab === 'home' && !single) draw(d.more); homeBadge(); }
      if (kind === 'profile') { prof = d; prof.posts = arr(d.posts); if (d.mine) me = { uid: d.uid, avatar: d.avatar }; if (tab === 'me' && !single) draw(); }
      if (kind === 'post') { if (!d) { stack.pop(); return toast('ZenPic', 'Poza nu mai există.'); } single = d; draw(); }
      if (kind === 'likes') setLike(d);
      if (kind === 'comments' && comFor === d.id) { const l = arr(d.list); every(d.id).forEach(p => p.comments = l.length); $('pShL').innerHTML = l.map(c => `<div class="pn" style="cursor:default">${av(c)}<p><b>${esc(c.name)}</b> <time>${ago(c.ts)}</time><br>${esc(c.text)}</p>${c.del ? `<i class="dl" data-uncom="${c.id}">${I(ic.x)}</i>` : ''}</div>`).join('') || '<div class="empty">Fii primul care comentează.</div>'; }
      if (kind === 'notes') { notes = arr(d); badge = 0; homeBadge(); if (tab === 'notes' && !single) draw(); }
      if (kind === 'search') { found = { users: arr(d.users), posts: arr(d.posts) }; if (tab === 'search' && !single) drawFound(); }
      if (kind === 'badge') { badge = d; homeBadge(); if ($('v-pics').classList.contains('show')) draw(true); }
      if (kind === 'posted') { $('pEdit').classList.remove('on'); mode = 'all'; tab = 'home'; single = null; draw(); }
      if (kind === 'gone') { feed = feed.filter(p => p.id !== d); if (prof) prof.posts = prof.posts.filter(p => p.id !== d); stories.forEach(s => s.items = s.items.filter(x => x.id !== d)); stories = stories.filter(s => s.items.length); single = null; draw(true); }
    },
  };

  // date de probă, când pagina e deschisă în afara jocului
  const DP = [['Andrei_Pop', 'Vinewood', '#ff8a4c', '#7b2ff7', 'Apusul de pe dealuri 🌅', 24], ['Mara_Ionescu', 'Santa Maria Beach', '#00c2ff', '#0b2a6b', 'Prima ieșire cu mașina nouă', 1], ['Misu', 'Grove Street', '#2ee59d', '#06324a', '', 7]];
  const art = (a, b, n) => 'data:image/svg+xml,' + encodeURIComponent(`<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 540 675"><defs><linearGradient id="g" x1="0" y1="0" x2="0" y2="1"><stop stop-color="${a}"/><stop offset="1" stop-color="${b}"/></linearGradient></defs><rect width="540" height="675" fill="url(#g)"/><circle cx="${150 + n * 110}" cy="230" r="70" fill="#fff" opacity=".75"/><path d="M0 520l130-150 110 120 120-190 180 220v155H0z" fill="#05070f" opacity=".75"/></svg>`);
  function demo(a, x) {
    const P = DP.map((d, i) => ({ id: i + 1, uid: i + 1, name: d[0], avatar: i === 1 ? 2 : 0, zone: d[1], caption: d[4], filter: i ? 'normal' : 'cald', ts: Date.now() / 1000 - 4000 * (i + 1), likes: d[5], comments: 2 - i, liked: i === 1, mine: i === 2, del: i === 2 }));
    const S = [0, 1].map(i => ({ uid: i + 1, name: DP[i][0], avatar: P[i].avatar, items: [{ id: i + 1, ts: Date.now() / 1000 - 900, caption: 'În seara asta la cursă!', filter: 'normal' }] }));
    if (a === 'img') x.split(',').forEach(k => { const i = parseInt(k); pic2(i, art(DP[(i - 1) % 3][2], DP[(i - 1) % 3][3], i)); });
    if (a === 'feed') pic3('feed', { mode: x, posts: P, stories: S, badge: 3, me: { uid: 3, avatar: 3 } });
    if (a === 'profile') pic3('profile', { uid: +x || 3, name: DP[(+x || 3) - 1][0], bio: 'Pilot de curse. Zenvix din prima zi.', avatar: +x || 3, mine: !x || +x === 3, followers: 128, following: 42, followed: false, posts: [...P, ...P, P[0]] });
    if (a === 'comments') pic3('comments', { id: +x, list: [{ id: 1, uid: 2, name: 'Mara_Ionescu', avatar: 2, text: 'Ce frumos! Unde e asta?', ts: Date.now() / 1000 - 300 }, { id: 2, uid: 3, name: 'Misu', avatar: 3, text: 'Lângă semnul Vinewood', ts: Date.now() / 1000 - 100, del: true }] });
    if (a === 'notes') pic3('notes', [{ kind: 'like', uid: 1, name: 'Andrei_Pop', avatar: 0, post: 1, ts: Date.now() / 1000 - 60, new: true }, { kind: 'follow', uid: 2, name: 'Mara_Ionescu', avatar: 2, ts: Date.now() / 1000 - 9000 }]);
    if (a === 'search') pic3('search', { users: S.map(s => ({ ...s, followers: 12 })), posts: x ? [] : [...P, ...P, ...P] });
    if (a === 'camera') edit(art('#ff8a4c', '#7b2ff7', 1));
  }
  const pic2 = (i, s) => setTimeout(() => window.pic.img(i, s), 20), pic3 = (k, d) => setTimeout(() => window.pic.on(k, d), 20);
})();
