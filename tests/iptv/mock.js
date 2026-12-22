// A stand-in Xtream Codes provider for development and tests: no real account, no real streams.
//   node tests/iptv/mock.js [port]        user "demo", password "demo pass+1"
// Every request goes to stdout as "<method> <path>", so a test can see what was asked for.
// VIDEO=<file>: what every film and episode plays.
// LIVE=<folder>: 0.ts, 1.ts ... of 4 s each, what every live channel plays, round and round.
// EXPIRED=1: the account has run out. SLOW=<ms>: the whole lists take that long. BIG=<n>: n films in all.
const http = require('http'), zlib = require('zlib');
const PORT = +process.argv[2] || 8899, USER = 'demo', PASS = 'demo pass+1', BIG = +process.env.BIG || 0;
const b64 = (s) => Buffer.from(s).toString('base64');
const cats = {
  live: ['News', 'Sports', 'Kids & Family', 'Documentaries', 'Music'].map((n, i) => ({ category_id: String(i + 1), category_name: n, parent_id: 0 })),
  vod: ['Action', 'Comedy', 'Drama', 'Animation', 'Sci-Fi & Fantasy'].map((n, i) => ({ category_id: String(i + 21), category_name: n, parent_id: 0 })),
  series: ['Crime Series', 'Comedy Series', 'Reality'].map((n, i) => ({ category_id: String(i + 41), category_name: n, parent_id: 0 })),
};
const pic = (k, id) => `http://127.0.0.1:${PORT}/img/${k}/${id}.svg.png`;
const live = [], vod = [], series = [];
const CH = ['One', 'Two', 'World', 'Prime', 'Plus', 'Max', 'Extra', 'City', 'Global', 'Arena', 'Studio', 'Classic'];
cats.live.forEach((c, ci) => CH.forEach((n, i) => live.push({ num: live.length + 1, name: `${c.category_name.split(' ')[0]} ${n} HD`, stream_type: 'live', stream_id: 1000 + live.length, stream_icon: i === 11 ? '' : pic('live', 1000 + live.length), epg_channel_id: null, added: '1700000000', category_id: c.category_id, category_ids: [+c.category_id], tv_archive: 0 })));
const A = ['Silent', 'Golden', 'Last', 'Broken', 'Midnight', 'Hidden', 'Crimson', 'Frozen'], B = ['Harbor', 'Signal', 'Garden', 'Empire', 'Letter', 'Horizon'];
cats.vod.forEach((c, ci) => { for (let i = 0; i < 26; i++) { const id = 5000 + vod.length; vod.push({ num: vod.length + 1, name: `The ${A[(i + ci) % 8]} ${B[(i * 5 + ci) % 6]} ${i > 5 ? i : ''}`.trim() + ` (${2000 + (i + ci) % 25})`, stream_type: 'movie', stream_id: id, stream_icon: pic('vod', id), rating: String(5 + (i % 45) / 10), added: String(1700000000 + id * 100), category_id: c.category_id, container_extension: i % 2 ? 'mkv' : 'mp4' }); } });
for (let i = vod.length; i < BIG; i++) vod.push({ num: i, name: `Bulk film ${i} (2010)`, stream_type: 'movie', stream_id: 100000 + i, stream_icon: pic('vod', i), rating: 6.1, added: '1600000000', category_id: '23', container_extension: 'mp4', custom_sid: null, direct_source: '' });
// FAMOUS=1: the first films and series carry real names, to see artwork looked up by title
if (process.env.FAMOUS) ['Inception (2010)', 'EN - Interstellar (2014) [4K]', 'Dune ( 2021 )', 'Blade Runner 2049 (2017)', 'The Dark Knight (2008)', 'Mad Max: Fury Road (2015)', 'Arrival (2016)', 'La La Land (2016)', 'Parasite (2019)', 'Coco (2017)', 'Gladiator (2000)', 'Joker (2019)'].forEach((n, i) => [0, 26, 52].forEach((k) => { vod[k + i].name = n; vod[k + i].added = String(1790000000 - i); }));
// ARABIC=1: Arabic films without backdrops of their own, and a stand-in for TMDB's search that knows them (/3/...)
const AR = ['الشاطر (2025)', 'صقر وكناريا (2026)', 'ولنا في الخيال حب (2025) 4K', 'المهايطية ( 2026 )', 'درويش (2025)', 'الجواهرجي (2026)'];
if (process.env.ARABIC) AR.forEach((n, i) => [0, 26, 52].forEach((k) => { vod[k + i].name = n; vod[k + i].added = String(1790000000 - i); }));
const MATCH = 'ملخص مباراة برشلونة و ريال مدريد | الدوري الاسباني - الجولة 17 (26-27)';
if (process.env.ARABIC) { [6, 32, 58].forEach((k) => { vod[k].name = MATCH; vod[k].added = '1795000000'; }); cats.vod[cats.vod.length - 1].category_name = 'ملخصات المباريات'; }
const YEAR = new Date().getUTCFullYear(), ago = (d) => new Date(Date.now() - d * 864e5).toISOString().slice(0, 10);
// what is new in the region (discover, now playing): the Arabic films in another order than the provider's
const fresh = () => ({ results: [4, 1, 0].map((i, k) => ({ id: 900 + i, title: AR[i].replace(/ *\(.*/, ''), original_title: 'x', original_language: 'ar', popularity: 5, release_date: ago(20 + 40 * k) })).concat({ id: 990, title: 'Not at this provider', original_title: '', original_language: 'en', popularity: 900, release_date: ago(1) }) });
if (process.env.ARABIC) [4, 1, 0].forEach((i, k) => [0, 26, 52].forEach((b) => { vod[b + i].name = vod[b + i].name.replace(/20\d\d/, ago(20 + 40 * k).slice(0, 4)); }));
const tmdb = (u) => { if (!/search/.test(u.pathname)) return u.pathname.includes('movie') ? fresh() : { results: [{ id: 700, name: 'Silent District', original_name: '', original_language: 'en', popularity: 40, first_air_date: '2019-04-02', vote_count: 9 }] }; const q = u.searchParams.get('query'), n = AR.find((x) => x.startsWith(q + ' (')); return { results: n ? [{ title: q, original_title: q, original_language: 'ar', release_date: n.match(/20\d\d/)[0] + '-05-01', backdrop_path: '/8ZTVqvKDQ8emSGUEMjsS4yHAwrp.jpg', poster_path: null }] : [] }; };
cats.series.forEach((c, ci) => { for (let i = 0; i < 14; i++) { const id = 800 + series.length; series.push({ num: series.length + 1, name: `${A[(i + ci * 3) % 8]} ${['District', 'Avenue', 'Case', 'Family'][i % 4]}`, series_id: id, cover: pic('series', id), plot: 'A show.', genre: 'Crime, Drama', releaseDate: '2019-04-02', last_modified: String(1690000000 + id), rating: '7.4', category_id: c.category_id }); } });
if (process.env.FAMOUS) ['Breaking Bad', 'Dark', 'Chernobyl', 'The Crown', 'Better Call Saul', 'Severance'].forEach((n, i) => [0, 14, 28].forEach((k) => { series[k + i].name = n; }));
const vodInfo = (id) => { const v = vod.find((x) => x.stream_id === id); if (!v) return { info: [], movie_data: [] };
  return { info: { name: v.name, youtube_trailer: process.env.TRAILER || '', movie_image: v.stream_icon, backdrop_path: process.env.ARABIC ? [] : [pic('back', id)], plot: 'A harbour town wakes to a signal nobody sent, and the one person who can read it has been gone for twenty years.', genre: 'Drama, Mystery', director: 'R. Vale', cast: 'Mara Quill, Jon Ferro, Ida Lund', releasedate: '2014-09-12', duration_secs: 6720, duration: '01:52:00', rating: '7.2', video: { codec_name: 'h264', width: 1920, height: 804 }, audio: { codec_name: 'aac' } }, movie_data: { stream_id: id, name: v.name, added: v.added, category_id: v.category_id, container_extension: v.container_extension } }; };
const seriesInfo = (id) => { const s = series.find((x) => x.series_id === id); if (!s) return []; const episodes = {};
  for (const se of [1, 2]) episodes[se] = Array.from({ length: 6 }, (_, i) => ({ id: String(id * 100 + se * 10 + i), episode_num: i + 1, title: `${s.name} - S0${se}E0${i + 1} - ${['Arrivals', 'The Ledger', 'Cold Water', 'Two Doors', 'Static', 'Homecoming'][i]}`, container_extension: 'mkv', added: '1650000000', season: se, info: { movie_image: pic('ep', id * 100 + se * 10 + i), plot: 'Something is found that was meant to stay lost.', releasedate: `20${18 + se}-04-0${i + 1}`, duration_secs: 2700 } }));
  return { seasons: [], info: { ...s, backdrop_path: [pic('back', id)], cast: 'Mara Quill, Jon Ferro', director: 'R. Vale', episode_run_time: '45' }, episodes }; };
// a flat coloured PNG, its colours from the id
const crcT = Array.from({ length: 256 }, (_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; return c >>> 0; });
const crc = (b) => { let c = 0xffffffff; for (const x of b) c = crcT[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
const chunk = (t, d) => { const b = Buffer.concat([Buffer.from(t), d]), o = Buffer.alloc(b.length + 8); o.writeUInt32BE(d.length); b.copy(o, 4); o.writeUInt32BE(crc(b), b.length + 4); return o; };
const png = (w, h, id, logo) => { const hue = (id * 47) % 360, rgb = (l) => { const f = (n) => { const k = (n + hue / 30) % 12; return Math.round(255 * (l - 0.55 * Math.min(l, 1 - l) * Math.max(-1, Math.min(k - 3, 9 - k, 1)))); }; return [f(0), f(8), f(4)]; };
  const raw = Buffer.alloc((w * 4 + 1) * h); for (let y = 0; y < h; y++) { const c = rgb(0.55 - 0.4 * y / h); for (let x = 0; x < w; x++) { const o = y * (w * 4 + 1) + 1 + x * 4, d = Math.hypot(x - w / 2, y - h / 2) < Math.min(w, h) * 0.3; raw[o] = d ? 235 : c[0]; raw[o + 1] = d ? 235 : c[1]; raw[o + 2] = d ? 245 : c[2]; raw[o + 3] = logo && !d ? 0 : 255; } }
  const ih = Buffer.alloc(13); ih.writeUInt32BE(w, 0); ih.writeUInt32BE(h, 4); ih[8] = 8; ih[9] = 6; return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ih), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]); };

http.createServer((q, r) => {
  const u = new URL(q.url, 'http://x'), p = u.searchParams, a = p.get('action'), cat = p.get('category_id');
  if (!u.pathname.startsWith('/img/')) console.log(q.method, decodeURIComponent(u.pathname) + (a ? ` ${a}${cat ? ' cat=' + cat : ''}` : ''));
  const json = (o, ms) => setTimeout(() => { const b = Buffer.from(JSON.stringify(o)); const z = /gzip/.test(q.headers['accept-encoding'] || ''); r.writeHead(200, { 'content-type': 'application/json', ...(z ? { 'content-encoding': 'gzip' } : {}) }); r.end(z ? zlib.gzipSync(b) : b); }, ms || 0);
  if (u.pathname.startsWith('/3/')) return json(tmdb(u));
  if (u.pathname === '/player_api.php') {
    if (p.get('username') !== USER || p.get('password') !== PASS) return json({ user_info: { auth: 0 } });
    const by = (l) => (cat ? l.filter((x) => x.category_id === cat) : l), slow = cat ? 0 : +process.env.SLOW || 0;
    switch (a) {
      case null: return json({ user_info: { username: USER, password: PASS, auth: 1, status: process.env.EXPIRED ? 'Expired' : 'Active', exp_date: String(Math.floor(Date.now() / 1000) + 86400 * 90), is_trial: '0', active_cons: '0', max_connections: '1', allowed_output_formats: ['m3u8', 'ts'] }, server_info: { url: '127.0.0.1', port: String(PORT), server_protocol: 'http' } });
      case 'get_live_categories': return json(cats.live); case 'get_vod_categories': return json(cats.vod); case 'get_series_categories': return json(cats.series);
      case 'get_live_streams': return json(by(live), slow); case 'get_vod_streams': return json(by(vod), slow); case 'get_series': return json(by(series), slow);
      case 'get_vod_info': return json(vodInfo(+p.get('vod_id'))); case 'get_series_info': return json(seriesInfo(+p.get('series_id')));
      case 'get_short_epg': return json({ epg_listings: [{ title: b64('Evening headlines'), description: b64('') }, { title: b64('Weather'), description: b64('') }] });
      default: return json([]); } }
  let m = u.pathname.match(/^\/img\/(\w+)\/(\d+)/);
  if (m) { const [w, h] = m[1] === 'back' ? [640, 360] : m[1] === 'ep' ? [320, 180] : m[1] === 'live' ? [256, 256] : [200, 300]; r.writeHead(200, { 'content-type': 'image/png' }); return r.end(png(w, h, +m[2], m[1] === 'live')); }
  if (process.env.LIVE && /^\/live\/.*\.(m3u8|ts)$/.test(u.pathname)) {
    const fs = require('fs'), dir = process.env.LIVE, n = fs.readdirSync(dir).filter((f) => /^\d+\.ts$/.test(f)).length, at = Math.floor(Date.now() / 4000), seg = /seg(\d+)\.ts$/.exec(u.pathname);
    if (seg) { r.writeHead(200, { 'content-type': 'video/mp2t' }); return fs.createReadStream(`${dir}/${+seg[1] % n}.ts`).pipe(r); }
    r.writeHead(200, { 'content-type': 'application/vnd.apple.mpegurl' });
    return r.end(`#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:5\n#EXT-X-MEDIA-SEQUENCE:${at - 4}\n#EXT-X-DISCONTINUITY-SEQUENCE:${Math.floor((at - 4) / n)}\n` + [4, 3, 2, 1].map((k) => ((at - k) % n ? '' : '#EXT-X-DISCONTINUITY\n') + `#EXTINF:4,\nseg${at - k}.ts\n`).join('')); }
  if (/^\/live\/.*\.m3u8$/.test(u.pathname)) { r.writeHead(200, { 'content-type': 'application/vnd.apple.mpegurl' }); return r.end('#EXTM3U\n#EXT-X-TARGETDURATION:6\n#EXT-X-MEDIA-SEQUENCE:1\n#EXTINF:6,\nseg1.ts\n'); }
  if (process.env.VIDEO && /^\/(movie|series|live)\//.test(u.pathname)) { const fs = require('fs'), size = fs.statSync(process.env.VIDEO).size, g = /bytes=(\d+)-(\d*)/.exec(q.headers.range || ''), from = g ? +g[1] : 0, to = g && g[2] ? +g[2] : size - 1;
    r.writeHead(g ? 206 : 200, { 'content-type': 'video/mp4', 'accept-ranges': 'bytes', 'content-length': to - from + 1, ...(g ? { 'content-range': `bytes ${from}-${to}/${size}` } : {}) }); return fs.createReadStream(process.env.VIDEO, { start: from, end: to }).on('error', () => r.destroy()).pipe(r); }
  r.writeHead(404); r.end();
}).listen(PORT, '0.0.0.0', () => console.log('ready ' + PORT));
