# Builds Docs/_view/index.html: every page of the program document with its Mermaid diagrams drawn, and what changed
# in the document lately (each commit's diff of Docs/), so a design change can be reviewed in one place.
#   python Docs/view.py          then open Docs/_view/index.html
import html, json, os, subprocess

DOCS = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(DOCS)
OUT = os.path.join(DOCS, "_view")
RECENT = 12  # commits of Docs/ history shown


def git(*args):
    r = subprocess.run(["git", "-C", REPO, *args], capture_output=True)
    return r.stdout.decode("utf-8", "replace")


def pages():
    names = sorted(n for n in os.listdir(DOCS) if n.endswith(".md"))
    names.sort(key=lambda n: (n != "README.md", n))  # the index first
    archive = os.path.join(DOCS, "archive")
    if os.path.isdir(archive):
        names += sorted("archive/" + n for n in os.listdir(archive) if n.endswith(".md"))
    out = []
    for n in names:
        text = open(os.path.join(DOCS, n), encoding="utf-8").read()
        title = next((l[2:].strip() for l in text.splitlines() if l.startswith("# ")), n)
        if n.startswith("archive/"):
            title += " (archive)"
        last = git("log", "-1", "--format=%h|%ad|%s", "--date=short", "--", f"Docs/{n}").strip()
        dirty = bool(git("status", "--porcelain", "--", f"Docs/{n}").strip())
        out.append({"file": n, "title": title, "text": text, "last": last, "dirty": dirty})
    return out


def history():
    log = git("log", f"-{RECENT}", "--format=%H|%h|%ad|%s", "--date=format:%m/%d %H:%M", "--", "Docs/").strip().splitlines()
    out = []
    for line in log:
        full, short, date, subject = line.split("|", 3)
        diff = git("show", "--format=", "--unified=2", full, "--", "Docs/")
        files = git("show", "--format=", "--name-only", full, "--", "Docs/").split()
        out.append({"hash": short, "date": date, "subject": subject, "files": files, "diff": diff})
    pending = git("diff", "--unified=2", "HEAD", "--", "Docs/")
    return out, pending


TEMPLATE = """<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>BADASS Program Document</title>
<style>
:root{--bg:#f3f5f7;--card:#fff;--ink:#1c252e;--muted:#5b6875;--line:#d3dbe2;--soft:#eef2f5;--accent:#c2581f;--add:#dcefe2;--del:#f9e1e1;--addink:#1f6b3a;--delink:#a02c2c}
@media (prefers-color-scheme:dark){:root:not([data-theme=light]){--bg:#13171b;--card:#1b2127;--ink:#e2e8ee;--muted:#98a5b1;--line:#34404b;--soft:#232b33;--accent:#f08a4b;--add:#1c3426;--del:#3b1e1e;--addink:#8fd6a5;--delink:#f09a9a}}
:root[data-theme=dark]{--bg:#13171b;--card:#1b2127;--ink:#e2e8ee;--muted:#98a5b1;--line:#34404b;--soft:#232b33;--accent:#f08a4b;--add:#1c3426;--del:#3b1e1e;--addink:#8fd6a5;--delink:#f09a9a}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.65 "Segoe UI","Noto Sans JP",system-ui,sans-serif}
.layout{display:grid;grid-template-columns:250px 1fr;min-height:100vh}
nav{background:var(--card);border-right:1px solid var(--line);padding:18px 14px;position:sticky;top:0;height:100vh;overflow:auto}
nav h1{font-size:16px;margin:0 0 12px}nav a{display:block;padding:6px 8px;border-radius:6px;color:var(--ink);text-decoration:none;font-size:14px}
nav a:hover{background:var(--soft)}nav a.on{background:var(--soft);font-weight:600}nav .meta{display:block;font-size:11px;color:var(--muted)}
nav .dirty{color:var(--accent);font-weight:600}
main{padding:24px 28px 80px;max-width:1100px;width:100%;overflow-x:hidden}
.doc{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:20px 26px}
.doc h1{font-size:26px;margin:0 0 8px}.doc h2{font-size:20px;margin:24px 0 8px}.doc h3{font-size:16px}
.doc table{border-collapse:collapse;width:100%;font-size:14px;margin:8px 0;display:block;overflow-x:auto}
.doc th,.doc td{border-bottom:1px solid var(--line);padding:6px 8px;text-align:left;vertical-align:top}.doc th{background:var(--soft)}
.doc code{font-family:Consolas,"Cascadia Mono",monospace;font-size:13px;background:var(--soft);padding:1px 4px;border-radius:4px}
.doc pre:not(.mermaid){background:var(--soft);padding:10px 12px;border-radius:6px;overflow-x:auto}
.mermaid{background:var(--card);text-align:center;overflow-x:auto;margin:10px 0}
.changes h2{font-size:20px;margin:28px 0 8px}.commit{background:var(--card);border:1px solid var(--line);border-radius:8px;margin:8px 0}
.commit summary{cursor:pointer;padding:8px 12px;font-size:14px}.commit summary b{font-family:Consolas,monospace;font-weight:600;margin-right:8px}
.commit .files{color:var(--muted);font-size:12px;margin-left:8px}
.diff{margin:0;padding:8px 12px;font:12px/1.45 Consolas,"Cascadia Mono",monospace;overflow-x:auto;border-top:1px solid var(--line)}
.diff .a{background:var(--add);color:var(--addink);display:block}.diff .d{background:var(--del);color:var(--delink);display:block}.diff .h{color:var(--muted);display:block}
.hint{color:var(--muted);font-size:13px}
@media (max-width:760px){.layout{grid-template-columns:1fr}nav{position:static;height:auto}}
</style></head><body>
<div class="layout"><nav><h1>Program document</h1><div id="nav"></div><a href="#changes">What changed</a></nav>
<main><div id="page"></div><section class="changes" id="changes-section"></section></main></div>
<script id="data" type="application/json">__DATA__</script>
<script src="https://cdn.jsdelivr.net/npm/marked@12.0.2/marked.min.js"></script>
<script src="https://cdn.jsdelivr.net/npm/mermaid@11.4.1/dist/mermaid.min.js"></script>
<script>
const data = JSON.parse(document.getElementById('data').textContent);
const dark = matchMedia('(prefers-color-scheme: dark)').matches;
const online = typeof marked !== 'undefined' && typeof mermaid !== 'undefined';
if (online) mermaid.initialize({ startOnLoad:false, theme: dark ? 'dark' : 'default', securityLevel:'loose' });
function esc(s){ return s.replace(/[&<>]/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;'}[c])); }
const nav = document.getElementById('nav');
data.pages.forEach(p => {
  const a = document.createElement('a'); a.href = '#' + p.file; a.dataset.file = p.file;
  const last = p.last ? p.last.split('|') : null;
  a.innerHTML = esc(p.title) + '<span class="meta">' + (p.dirty ? '<span class="dirty">changed, not committed</span>' : last ? esc(last[1] + ' · ' + last[0]) : 'not committed yet') + '</span>';
  nav.appendChild(a);
});
async function show(file){
  const p = data.pages.find(x => x.file === file) || data.pages[0];
  document.querySelectorAll('nav a').forEach(a => a.classList.toggle('on', a.dataset.file === p.file));
  const div = document.createElement('div'); div.className = 'doc';
  if (!online) {
    div.innerHTML = '<p class="hint">The diagrams need internet: this page draws Markdown and Mermaid with marked and mermaid from cdn.jsdelivr.net. Showing the plain text.</p><pre>' + esc(p.text) + '</pre>';
    document.getElementById('page').replaceChildren(div); return;
  }
  div.innerHTML = marked.parse(p.text);
  div.querySelectorAll('pre code.language-mermaid').forEach(code => {
    const pre = document.createElement('pre'); pre.className = 'mermaid'; pre.textContent = code.textContent;
    code.parentElement.replaceWith(pre);
  });
  div.querySelectorAll('a[href$=".md"]').forEach(a => { a.href = '#' + a.getAttribute('href'); });
  const page = document.getElementById('page'); page.replaceChildren(div);
  try { await mermaid.run({ nodes: div.querySelectorAll('.mermaid') }); }
  catch (e) { const w = document.createElement('p'); w.className = 'hint'; w.textContent = 'A diagram has a syntax error: ' + e.message; div.prepend(w); }
  window.scrollTo(0, 0);
}
function diffHtml(text){
  return text.split('\\n').map(l => {
    const c = l.startsWith('+') && !l.startsWith('+++') ? 'a' : l.startsWith('-') && !l.startsWith('---') ? 'd' : (l.startsWith('@@') || l.startsWith('diff ')) ? 'h' : '';
    return c ? '<span class="' + c + '">' + esc(l) + '</span>' : esc(l) + '\\n';
  }).join('');
}
const ch = document.getElementById('changes-section');
let h = '<h2 id="changes">What changed in the document</h2><p class="hint">Newest first. Open a commit to see its diff.</p>';
if (data.pending) h += '<details class="commit" open><summary><b>now</b>changes not committed yet</summary><pre class="diff">' + diffHtml(data.pending) + '</pre></details>';
data.history.forEach(c => {
  h += '<details class="commit"><summary><b>' + esc(c.hash) + '</b>' + esc(c.date + '  ' + c.subject) + '<span class="files">' + esc(c.files.map(f => f.replace('Docs/','')).join(', ')) + '</span></summary><pre class="diff">' + diffHtml(c.diff) + '</pre></details>';
});
if (!data.history.length && !data.pending) h += '<p class="hint">No history yet.</p>';
ch.innerHTML = h;
function route(){ const f = decodeURIComponent(location.hash.slice(1)); if (f === 'changes') { ch.scrollIntoView(); return; } show(f); }
addEventListener('hashchange', route); route();
</script></body></html>
"""


def main():
    os.makedirs(OUT, exist_ok=True)
    hist, pending = history()
    data = {"pages": pages(), "history": hist, "pending": pending}
    blob = json.dumps(data, ensure_ascii=False).replace("</", "<\\/")
    path = os.path.join(OUT, "index.html")
    open(path, "w", encoding="utf-8").write(TEMPLATE.replace("__DATA__", blob))
    print("wrote", path, f"({len(data['pages'])} pages, {len(hist)} commits of history)")


if __name__ == "__main__":
    main()
