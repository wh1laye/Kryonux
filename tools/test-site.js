const fs = require('fs')
const path = require('path')

const root = path.join(path.dirname(__dirname), 'docs')
const pages = []
const walk = d => {
  for (const e of fs.readdirSync(d, { withFileTypes: true })) {
    const p = path.join(d, e.name)
    if (e.isDirectory()) walk(p)
    else if (e.name.endsWith('.html')) pages.push(p)
  }
}
walk(root)

let bad = 0
const fail = (f, m) => {
  bad++
  console.error('ошибка: ' + path.relative(root, f) + ': ' + m)
}

for (const f of pages) {
  const s = fs.readFileSync(f, 'utf8')
  const head = s.indexOf('<head>')
  const first = s.search(/<(link|script|meta|title)\b/)
  if (head >= 0 && first >= 0 && first < head) fail(f, 'теги до <head>')
  const ids = new Map()
  for (const m of s.matchAll(/\sid="([^"]+)"/g)) ids.set(m[1], (ids.get(m[1]) || 0) + 1)
  for (const [k, n] of ids) if (n > 1) fail(f, 'повторяется id ' + k)
  for (const m of s.matchAll(/\s(?:href|src)="([^"#?]+)(?:[?#][^"]*)?"/g)) {
    const u = m[1]
    if (/^(https?:|mailto:|data:|javascript:|\/\/)/.test(u) || /['+]/.test(u)) continue
    let t = path.resolve(path.dirname(f), u)
    if (u.endsWith('/') || (fs.existsSync(t) && fs.statSync(t).isDirectory())) t = path.join(t, 'index.html')
    if (!t.startsWith(root)) continue
    if (!fs.existsSync(t)) fail(f, 'нет файла ' + u)
  }
}

const repo = path.dirname(__dirname)
const skipDirs = new Set(['.git', '.github', 'docs', 'node_modules'])
const skipDocs = new Set(['AGENTS.md', 'CLAUDE.md', 'CHANGELOG.md'])
const mds = []
const walkMd = d => {
  for (const e of fs.readdirSync(d, { withFileTypes: true })) {
    if (e.isDirectory()) {
      if (!skipDirs.has(e.name)) walkMd(path.join(d, e.name))
    } else if (e.name.endsWith('.md')) mds.push(path.join(d, e.name))
  }
}
walkMd(repo)
const rel = f => path.relative(repo, f)
const slug = t => t.trim().toLowerCase().replace(/[`*_~]/g, '').replace(/[^\p{L}\p{N} _-]/gu, '').replace(/ /g, '-')
const anchors = f => {
  const set = new Set()
  let code = false
  for (const l of fs.readFileSync(f, 'utf8').split('\n')) {
    if (/^```/.test(l)) code = !code
    const m = !code && l.match(/^#{1,6}\s+(.+?)\s*#*$/)
    if (m) set.add(slug(m[1]))
  }
  return set
}
const switcher = (b, ru) => '🌐 [English](' + b + '.md) · [Русский](' + b + '.ru.md)'
for (const f of mds) {
  const isRu = f.endsWith('.ru.md')
  if (skipDocs.has(path.basename(f)) && path.dirname(f) === repo) continue
  const base = f.slice(0, -(isRu ? 6 : 3))
  const en = base + '.md'
  const ru = base + '.ru.md'
  if (!fs.existsSync(en) || !fs.existsSync(ru)) {
    fail(f, 'нет пары .md/.ru.md')
    continue
  }
  const s = fs.readFileSync(f, 'utf8')
  const first = s.split('\n')[0]
  if (first !== switcher(path.basename(base))) fail(f, 'первая строка должна быть переключателем языка: ' + switcher(path.basename(base)))
  const own = anchors(f)
  let code = false
  for (const l of s.split('\n').slice(1)) {
    if (/^```/.test(l)) code = !code
    if (code) continue
    for (const m of l.replace(/`[^`]*`/g, '').matchAll(/\]\(([^)\s]+)\)/g)) {
      const u = m[1]
      if (/^(https?:|mailto:)/.test(u)) continue
      const [p, a] = u.split('#')
      const t = p ? path.resolve(path.dirname(f), p) : f
      if (!fs.existsSync(t)) { fail(f, 'нет файла ' + u); continue }
      if (a && t.endsWith('.md') && !(t === f ? own : anchors(t)).has(a)) fail(f, 'нет якоря ' + u)
      if (isRu && p.endsWith('.md') && !p.endsWith('.ru.md') && fs.existsSync(t.slice(0, -3) + '.ru.md')) fail(f, 'ссылка на английскую версию: ' + u)
      if (!isRu && p.endsWith('.ru.md') && p !== path.basename(f)) fail(f, 'ссылка на русскую версию в английском файле: ' + u)
    }
  }
}

const base = JSON.parse(fs.readFileSync(path.join(__dirname, 'innerhtml-baseline.json'), 'utf8'))
const forum = path.join(root, 'forum')
for (const n of Object.keys(base)) {
  const c = (fs.readFileSync(path.join(forum, n), 'utf8').match(/innerHTML/g) || []).length
  if (c > base[n]) fail(path.join(forum, n), 'innerHTML: ' + c + ', в базе ' + base[n] + '; новый innerHTML проверь на esc() и подними число в tools/innerhtml-baseline.json')
}

if (bad) process.exit(1)
console.log('ok: проверено страниц ' + pages.length + ', документов ' + mds.length)
