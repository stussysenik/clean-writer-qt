// Clean Writer — web transpiler. The engine (writer.h) is the single source of
// truth; this file transpiles it into a standalone, zero-dependency web page.
//
// What "transpile" means here:
//   - The engine's LEXICON and the 9 theme palettes are emitted as JS data
//     (generated from engine data, never hand-copied -> one source of truth).
//   - The analysis logic (tokenize / classify / stats / song / markdown) is
//     a faithful JS port of the C++ engine. Same input -> same output.
//   - The result is a single HTML string: the deployable artifact. No CDN,
//     no build step, no runtime. The engine owns every key character.
//
// emit_writer_html(Document) -> complete standalone page.
#ifndef MUSE_WRITER_EMIT_H
#define MUSE_WRITER_EMIT_H

#include "muse/writer.h"

#include <sstream>
#include <string>
#include <string_view>

namespace writer {

// ---------------------------------------------------------------------------
// Small string helpers.
// ---------------------------------------------------------------------------
inline std::string js_escape(std::string_view s) {
    std::string o;
    o.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '\\': o += "\\\\"; break;
            case '\"': o += "\\\""; break;
            case '\'': o += "\\'"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            default: o += c; break;
        }
    }
    return o;
}

inline std::string hex3(const writer::Rgb& c) {
    char b[8];
    std::snprintf(b, sizeof(b), "#%02x%02x%02x", c.r, c.g, c.b);
    return b;
}
inline std::string css_rgba(const writer::Rgb& c) {
    char b[32];
    std::snprintf(b, sizeof(b), "rgba(%u,%u,%u,%.3f)", c.r, c.g, c.b, c.a / 255.0);
    return b;
}

// ---------------------------------------------------------------------------
// Transpile engine DATA into JS literals. Generated, never hand-maintained.
// ---------------------------------------------------------------------------

// The lexicon -> JS object literal: { "the":8, "time":0, ... }
inline std::string js_lexicon() {
    std::ostringstream o;
    o << "const LEX={";
    bool first = true;
    for (auto& [w, c] : lexicon()) {
        if (!first) o << ",";
        first = false;
        o << "\"" << js_escape(std::string(w)) << "\":" << static_cast<int>(c);
    }
    o << "};";
    return o.str();
}

// The 9 themes -> JS array of palette objects. ink is indexed by TokenClass.
inline std::string js_themes() {
    std::ostringstream o;
    o << "const THEMES=[";
    bool first = true;
    for (auto& t : all_themes()) {
        if (!first) o << ",";
        first = false;
        o << "{name:\"" << t.name << "\",bg:\"" << hex3(t.bg) << "\""
          << ",text:\"" << hex3(t.text) << "\""
          << ",muted:\"" << hex3(t.muted) << "\""
          << ",accent:\"" << hex3(t.accent) << "\""
          << ",selection:\"" << css_rgba(t.selection) << "\""
          << ",ink:[";
        bool f2 = true;
        for (int k = 0; k <= 13; ++k) {
            if (!f2) o << ",";
            f2 = false;
            auto it = t.ink.find(static_cast<TokenClass>(k));
            o << "\"" << hex3(it != t.ink.end() ? it->second : t.text) << "\"";
        }
        o << "]}";
    }
    o << "];";
    return o.str();
}

// ---------------------------------------------------------------------------
// The JS analysis engine — a faithful port of the C++ engine in writer.h.
// TokenClass numeric values match the C++ enum order exactly.
// ---------------------------------------------------------------------------
inline std::string js_engine() {
    return R"__CWINL__(
const TC={Noun:0,Verb:1,Adjective:2,Adverb:3,Pronoun:4,Preposition:5,Conjunction:6,Interjection:7,Determiner:8,Other:9,Url:10,Number:11,Hashtag:12,Email:13,Space:14,Punctuation:15,Newline:16};
const CLASS_LABEL=["noun","verb","adjective","adverb","pronoun","preposition","conjunction","interjection","determiner","other","url","number","hashtag","email","space","punctuation","newline"];
const MR={Blank:"Blank",Text:"Text",Heading1:"Heading1",Heading2:"Heading2",Heading3:"Heading3",Heading4:"Heading4",TodoOpen:"TodoOpen",TodoChecked:"TodoChecked",CodeFence:"CodeFence",Quote:"Quote",ListItem:"ListItem",Rule:"Rule",BoldItalic:"BoldItalic"};
function is_word(c){return c>=0&&c<=12;}

function tokenize(text){
  const out=[];let i=0;
  const punct=".,;:!?()[]{}\"<>/\\|@#$%^&*+=~`";
  while(i<text.length){
    if(text[i]==='\r'){const n=(i+1<text.length&&text[i+1]==='\n')?2:1;out.push({text:text.substr(i,n),cls:16,start:i,end:i+n});i+=n;continue;}
    if(text[i]==='\n'){out.push({text:'\n',cls:16,start:i,end:i+1});i++;continue;}
    if(/\s/.test(text[i])){let n=0;while(i+n<text.length&&/\s/.test(text[i+n])&&text[i+n]!=='\n'&&text[i+n]!=='\r')n++;out.push({text:text.substr(i,n),cls:14,start:i,end:i+n});i+=n;continue;}
    const leading=punct.includes(text[i]);let n=0;
    if(!leading){
      while(i+n<text.length){
        const c=text[i+n];
        if(/\s/.test(c)||c==='\n'||c==='\r')break;
        if(n>0&&punct.includes(c)&&c!=="'"&&c!=='-')break;
        if(c==="'"||c==='-'){const prev=n>0?text[i+n-1]:0;const next_ok=(i+n+1<text.length)&&/[a-zA-Z0-9]/.test(text[i+n+1]);if(n>0&&/[a-zA-Z0-9]/.test(prev)&&next_ok){n++;continue;}break;}
        n++;
      }
    }
    if(n>0){out.push({text:text.substr(i,n),cls:9,start:i,end:i+n});i+=n;continue;}
    out.push({text:text.substr(i,1),cls:15,start:i,end:i+1});i+=1;
  }
  return out;
}

function regex_category(word){
  if(/^(https?:\/\/|www\.)[^\s]+$/i.test(word))return 10;
  if(/^[^@\s]+@[^@\s]+\.[^\s]+$/.test(word))return 13;
  if(word.length>1&&word[0]==='#'){let a=true;for(let k=1;k<word.length;k++)if(!/[a-zA-Z0-9]/.test(word[k])){a=false;break;}if(a)return 12;}
  if(word.length>1&&word[0]==='@'){let a=true;for(let k=1;k<word.length;k++)if(!/[a-zA-Z0-9]/.test(word[k])){a=false;break;}if(a)return 12;}
  if(/^-?\d+(\.\d+)?(st|nd|rd|th)?$/.test(word))return 11;
  return 9;
}
function classify_word(word){
  const re=regex_category(word);if(re!==9)return re;
  let lower="";for(const ch of word){const code=ch.charCodeAt(0);if(code>=65&&code<=90)lower+=String.fromCharCode(code+32);else if(code>=97&&code<=122)lower+=ch;}
  if(!lower)return 9;
  if(LEX[lower]!==undefined)return LEX[lower];
  return suffix_guess(lower);
}
function suffix_guess(w){
  const rules=[["lessly",3],["fully",3],["wards",3],["wise",3],["tion",0],["sion",0],["ment",0],["ness",0],["ence",0],["ance",0],["ity",0],["ism",0],["ist",0],["dom",0],["ship",0],["hood",0],["ling",0],["ette",0],["ess",0],["eer",0],["let",0],["ious",2],["eous",2],["less",2],["able",2],["ible",2],["ful",2],["ous",2],["ive",2],["ial",2],["ical",2],["ant",2],["ent",2],["ary",2],["ory",2],["ish",2],["like",2],["some",2],["ingly",3],["edly",3],["ly",3],["ing",1],["ize",1],["ise",1],["ify",1],["ate",1],["en",1],["ed",1],["es",1],["s",1]];
  for(const [suf,c] of rules){if(w.length>suf.length+2&&w.endsWith(suf))return c;}
  return 0;
}
function analyze(text){const toks=tokenize(text);for(const t of toks)if(is_word(t.cls))t.cls=classify_word(t.text);return toks;}

function compute_stats(text){
  const s={characters:0,characters_no_space:0,words:0,sentences:0,paragraphs:0,reading_minutes:0,by_class:{}};
  s.characters=[...text].length;
  const toks=analyze(text);let sm=0,pn=false;
  for(const t of toks){
    if(is_word(t.cls)){s.words++;s.by_class[t.cls]=(s.by_class[t.cls]||0)+1;}
    if(t.cls===15&&(t.text==='.'||t.text==='!'||t.text==='?'))sm++;
    if(t.cls===16){if(pn)s.paragraphs++;pn=true;}else pn=false;
  }
  s.characters_no_space=s.characters;for(const ch of text)if(/\s/.test(ch))s.characters_no_space--;
  s.sentences=sm>0?sm:(s.words>0?1:0);
  if(s.words===0)s.paragraphs=0;else s.paragraphs=Math.max(1,s.paragraphs+1);
  s.reading_minutes=Math.floor((s.words+224)/225);
  if(s.words>0&&s.reading_minutes===0)s.reading_minutes=1;
  return s;
}

function syllable_count(word){
  let i=0,count=0;const n=word.length;const is_v=c=>'aeiouy'.includes(c);let pv=false;
  while(i<n){const c=word[i];if(/[a-zA-Z]/.test(c)){const v=is_v(c.toLowerCase());if(v&&!pv)count++;pv=v;}else pv=false;i++;}
  if(n>2&&word[n-1].toLowerCase()==='e'&&!is_v(word[n-2].toLowerCase())&&count>1)count--;
  return Math.max(1,count);
}
function rhyme_tail(word){
  let w="";for(const ch of word)if(/[a-zA-Z]/.test(ch))w+=ch.toLowerCase();
  if(!w)return "";const is_v=c=>'aeiouy'.includes(c);let lv=-1;
  for(let i=0;i<w.length;i++){if(is_v(w[i])){if(lv===-1||(i>0&&!is_v(w[i-1])))lv=i;}}
  if(lv===-1)return w;return w.slice(lv);
}
function analyze_song(text){
  const song={lines:[],groups:0};let i=0,ls=0;
  const push=end=>{let l={start_byte:ls,text:text.slice(ls,end),syllables:0,rhyme_group:-1};while(l.text&&(l.text.endsWith('\r')||l.text.endsWith('\n')))l.text=l.text.slice(0,-1);const toks=tokenize(l.text);for(const t of toks)if(is_word(t.cls))l.syllables+=syllable_count(t.text);song.lines.push(l);};
  while(i<text.length){if(text[i]==='\n'){push(i);i++;ls=i;}else if(text[i]==='\r'){push(i);i++;if(i<text.length&&text[i]==='\n')i++;ls=i;}else i++;}
  push(text.length);
  const tg={};let ng=0;
  for(const l of song.lines){const toks=tokenize(l.text);let lw="";for(const t of toks)if(is_word(t.cls))lw=t.text;if(!lw){l.rhyme_group=-1;continue;}const tail=rhyme_tail(lw);if(tg[tail]===undefined){tg[tail]=ng;l.rhyme_group=ng++;}else l.rhyme_group=tg[tail];}
  song.groups=ng;return song;
}

function md_detect(raw){
  let blank=true;for(const c of raw)if(!/\s/.test(c)){blank=false;break;}
  if(blank)return"Blank";
  if(raw.slice(0,4)==="---"||raw.slice(0,3)==="***")return"Rule";
  if(raw.slice(0,2)==="# ")return"Heading1";
  if(raw.slice(0,3)==="## ")return"Heading2";
  if(raw.slice(0,4)==="### ")return"Heading3";
  if(raw.slice(0,5)==="#### ")return"Heading4";
  if(raw.slice(0,5)==="- [ ]"||raw.slice(0,5)==="- [x]"||raw.slice(0,5)==="- [X]")return(raw[3]==='x'||raw[3]==='X')?"TodoChecked":"TodoOpen";
  if(raw[0]==='`'&&raw.length>=3){let f=true;for(let k=0;k<3&&k<raw.length;k++)if(raw[k]!=='`')f=false;if(f)return"CodeFence";}
  if(raw.slice(0,2)==="> ")return"Quote";
  if(raw.slice(0,2)==="- ")return"ListItem";
  if(raw.includes("***")||raw.includes("___"))return"BoldItalic";
  return"Text";
}
function analyze_markdown(text){
  const out=[];let i=0,start=0;
  const push=end=>{out.push({start_byte:start,text:text.slice(start,end),role:md_detect(text.slice(start,end))});};
  while(i<text.length){if(text[i]==='\n'){push(i);i++;start=i;}else if(text[i]==='\r'){push(i);i++;if(i<text.length&&text[i]==='\n')i++;start=i;}else i++;}
  push(text.length);return out;
}
)__CWINL__";
}

// ---------------------------------------------------------------------------
// The UI wiring — the app that runs in the page. Reads the transpiled engine.
// ---------------------------------------------------------------------------
inline std::string js_ui() {
    return R"__CWINL__(
function esc(s){return s.replace(/&/g,"&amp;").replace(/</g,"&lt;").replace(/>/g,"&gt;");}
function inkOf(theme,cls){return(theme.ink&&theme.ink[cls])?theme.ink[cls]:theme.text;}

const editor=document.getElementById('editor');
const layer=document.getElementById('layer');
const statsEl=document.getElementById('stats');
const legendEl=document.getElementById('legend');
const songPanel=document.getElementById('song');
const readView=document.getElementById('read');
const themeSwatch=document.getElementById('themes');

let curTheme=0,songMode=false,readMode=false,typewriter=false;

function renderWrite(){
  const text=editor.value;const toks=analyze(text);const theme=THEMES[curTheme];
  let h="";
  for(const t of toks){
    if(t.cls===16){h+='\n';continue;}
    const col=inkOf(theme,t.cls);const e=esc(t.text);
    if(t.cls===14)h+=e;else h+='<span style="color:'+col+'">'+e+'</span>';
  }
  layer.innerHTML=h;
  renderStats(text);if(songMode)renderSong(text);
}
function renderStats(text){
  const s=compute_stats(text);
  statsEl.innerHTML='<b>'+s.words+'</b> words &middot; <b>'+s.characters_no_space+'</b> chars &middot; <b>'+s.sentences+'</b> sentences &middot; <b>'+s.paragraphs+'</b> paragraphs &middot; <b>'+s.reading_minutes+'</b> min read';
  let leg='';const order=[0,1,2,3,10,11,12,13,4,5,6,7,8];
  for(const k of order){if(s.by_class[k]){leg+='<span class="lg" style="background:'+THEMES[curTheme].ink[k]+'"></span>'+CLASS_LABEL[k]+' <c>'+s.by_class[k]+'</c> ';}}
  legendEl.innerHTML=leg;
}
function renderSong(text){
  const song=analyze_song(text);const groupLabels={};
  let h='<div class="songhead">Syllables &amp; rhyme</div>';
  for(const l of song.lines){let label="";if(l.rhyme_group>=0){if(groupLabels[l.rhyme_group]===undefined)groupLabels[l.rhyme_group]=String.fromCharCode(65+Object.keys(groupLabels).length);label=groupLabels[l.rhyme_group];}h+='<div class="songline"><span class="syl">'+(l.syllables||'')+'</span><span class="sg">'+(label||'·')+'</span><span class="st">'+esc(l.text)+'</span></div>';}
  songPanel.innerHTML=h;songPanel.style.display='block';
}
function inlineTokens(line){const toks=analyze(line);const theme=THEMES[curTheme];let h="";for(const t of toks){const col=inkOf(theme,t.cls);if(t.cls===14||t.cls===16)h+=esc(t.text);else h+='<span style="color:'+col+'">'+esc(t.text)+'</span>';}return h;}
function renderRead(){
  const lines=analyze_markdown(editor.value);const theme=THEMES[curTheme];
  let html="";let inFence=false,fenceBuf=[];
  for(const l of lines){
    if(l.role==="CodeFence"){inFence=!inFence;if(inFence)fenceBuf=[];else html+="<pre class='code'>"+esc(fenceBuf.join("\n"))+"</pre>";continue;}
    if(inFence){fenceBuf.push(l.text);continue;}
    switch(l.role){
      case"Heading1":html+="<h1>"+inlineTokens(l.text.slice(2))+"</h1>";break;
      case"Heading2":html+="<h2>"+inlineTokens(l.text.slice(3))+"</h2>";break;
      case"Heading3":html+="<h3>"+inlineTokens(l.text.slice(4))+"</h3>";break;
      case"Heading4":html+="<h4>"+inlineTokens(l.text.slice(5))+"</h4>";break;
      case"Quote":html+="<blockquote>"+inlineTokens(l.text.slice(2))+"</blockquote>";break;
      case"TodoOpen":html+="<p class='todo'><span class='box'></span>"+inlineTokens(l.text.slice(5))+"</p>";break;
      case"TodoChecked":html+="<p class='todo done'><span class='box'>✓</span>"+inlineTokens(l.text.slice(5))+"</p>";break;
      case"ListItem":html+="<p class='listitem'>"+inlineTokens(l.text.slice(2))+"</p>";break;
      case"Rule":html+="<hr/>";break;
      case"Blank":html+="<p class='blank'>&nbsp;</p>";break;
      default:html+="<p>"+inlineTokens(l.text)+"</p>";break;
    }
  }
  readView.innerHTML=html;
}
function applyTheme(idx){
  curTheme=idx;const t=THEMES[idx];
  document.documentElement.style.setProperty('--bg',t.bg);
  document.documentElement.style.setProperty('--text',t.text);
  document.documentElement.style.setProperty('--muted',t.muted);
  document.documentElement.style.setProperty('--accent',t.accent);
  document.documentElement.style.setProperty('--selection',t.selection);
  document.documentElement.style.setProperty('--layer-bg',t.bg);
  themeSwatch.querySelectorAll('.sw').forEach((s)=>{s.classList.toggle('on',parseInt(s.dataset.i)===idx);});
  renderWrite();
}
function buildSwatches(){
  THEMES.forEach((t,i)=>{const s=document.createElement('span');s.className='sw';s.dataset.i=i;s.style.background=t.bg;s.title=t.name;s.onclick=()=>applyTheme(i);themeSwatch.appendChild(s);});
}

editor.addEventListener('input',()=>{renderWrite();if(readMode)renderRead();});
editor.addEventListener('scroll',()=>{layer.scrollTop=editor.scrollTop;layer.scrollLeft=editor.scrollLeft;});
editor.addEventListener('keydown',(e)=>{
  if(typewriter&&(e.key==='Backspace'||e.key==='Delete')){e.preventDefault();return;}
  if((e.key==='ArrowLeft'||e.key==='ArrowUp')&&typewriter)e.preventDefault();
});
document.getElementById('song-btn').addEventListener('click',(e)=>{songMode=!songMode;e.currentTarget.classList.toggle('on',songMode);songPanel.style.display=songMode?'block':'none';if(songMode)renderSong(editor.value);});
document.getElementById('read-btn').addEventListener('click',(e)=>{readMode=!readMode;e.currentTarget.classList.toggle('on',readMode);document.body.classList.toggle('read',readMode);if(readMode)renderRead();});
document.getElementById('tw-btn').addEventListener('click',(e)=>{typewriter=!typewriter;e.currentTarget.classList.toggle('on',typewriter);});
document.getElementById('export-btn').addEventListener('click',()=>{
  const blob=new Blob([editor.value],{type:'text/markdown'});
  const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download='document.md';a.click();URL.revokeObjectURL(a.href);
});

window.addEventListener('resize',()=>{layer.scrollTop=editor.scrollTop;layer.scrollLeft=editor.scrollLeft;});
buildSwatches();applyTheme(curTheme);
if(INITIAL_TEXT){editor.value=INITIAL_TEXT;renderWrite();}
)__CWINL__";
}

// ---------------------------------------------------------------------------
// The stylesheet (design tokens driven by --css vars set from the theme).
// ---------------------------------------------------------------------------
inline std::string css_style() {
    return R"__CSS__(*{box-sizing:border-box;margin:0;padding:0;}
html,body{height:100%;}
:root{--bg:#0f0f12;--text:#e8e8eb;--muted:#9699a2;--accent:#7fd1c8;--selection:rgba(127,209,200,.24);--layer-bg:#0f0f12;--font:'Iowan Old Style','Palatino','Georgia',serif;}
body{background:var(--bg);color:var(--text);font-family:var(--font);height:100vh;display:flex;flex-direction:column;overflow:hidden;transition:background .3s,color .3s;}
::selection{background:var(--selection);}
header{display:flex;align-items:center;gap:14px;padding:12px 20px;border-bottom:1px solid color-mix(in srgb,var(--muted) 22%,transparent);}
.brand{font-weight:600;letter-spacing:-.01em;font-size:15px;user-select:none;}
.brand small{display:block;font-weight:400;font-size:11px;color:var(--muted);letter-spacing:.04em;text-transform:uppercase;}
.group{display:flex;align-items:center;gap:6px;}
.spacer{flex:1;}
.btn{appearance:none;border:1px solid color-mix(in srgb,var(--muted) 30%,transparent);background:transparent;color:var(--muted);font-size:12px;padding:6px 12px;border-radius:999px;cursor:pointer;transition:all .15s;font-family:inherit;letter-spacing:.02em;}
.btn:hover{color:var(--text);border-color:var(--accent);}
.btn.on{background:var(--accent);color:var(--bg);border-color:var(--accent);font-weight:600;}
#themes{display:flex;gap:6px;align-items:center;}
.sw{width:16px;height:16px;border-radius:50%;cursor:pointer;border:2px solid transparent;transition:transform .15s;}
.sw:hover{transform:scale(1.18);}
.sw.on{border-color:var(--accent);}
.editor-wrap{position:relative;flex:1;overflow:hidden;}
#layer,#editor{position:absolute;inset:0;width:100%;height:100%;padding:48px 24%;font-family:var(--font);font-size:19px;line-height:1.75;letter-spacing:.01em;border:none;outline:none;white-space:pre-wrap;overflow-wrap:break-word;word-break:break-word;overflow:auto;tab-size:4;}
#editor{background:transparent;color:transparent;caret-color:var(--accent);resize:none;}
#layer{background:var(--layer-bg);color:var(--text);pointer-events:none;z-index:0;}
body.read #editor,body.read #layer{display:none;}
#read{position:absolute;inset:0;padding:48px 24%;overflow:auto;font-family:var(--font);font-size:19px;line-height:1.75;background:var(--layer-bg);display:none;}
body.read #read{display:block;}
#read h1{font-size:30px;font-weight:700;margin:.4em 0;letter-spacing:-.02em;}
#read h2{font-size:23px;font-weight:600;margin:.5em 0;}
#read h3{font-size:19px;font-weight:600;margin:.5em 0;}
#read blockquote{border-left:3px solid var(--accent);padding-left:16px;color:var(--muted);margin:.6em 0;font-style:italic;}
#read .todo{display:flex;gap:10px;align-items:baseline;}
#read .box{width:15px;height:15px;border:1.5px solid var(--muted);border-radius:4px;flex:0 0 auto;display:inline-flex;align-items:center;justify-content:center;font-size:11px;color:var(--accent);}
#read .todo.done .box{border-color:var(--accent);}
#read .todo.done{text-decoration:line-through;opacity:.6;}
#read .listitem{padding-left:18px;position:relative;}
#read .listitem::before{content:"•";position:absolute;left:0;color:var(--accent);}
#read hr{border:none;border-top:1px solid color-mix(in srgb,var(--muted) 40%,transparent);margin:1em 0;}
#read .code{background:color-mix(in srgb,var(--text) 6%,transparent);padding:14px 18px;border-radius:8px;font-family:ui-monospace,'SF Mono',Menlo,monospace;font-size:14px;line-height:1.5;overflow-x:auto;}
#read .blank{height:1em;}
footer{display:flex;align-items:center;gap:18px;padding:10px 24%;border-top:1px solid color-mix(in srgb,var(--muted) 22%,transparent);font-size:12px;color:var(--muted);overflow-x:auto;white-space:nowrap;}
#stats{font-variant-numeric:tabular-nums;}
#stats b{color:var(--text);}
#legend{display:flex;align-items:center;gap:12px;flex-wrap:wrap;}
#legend .lg{width:8px;height:8px;border-radius:50%;display:inline-block;margin-right:3px;}
#legend c{color:var(--text);}
#song{position:absolute;right:16px;top:16px;width:240px;max-height:70vh;overflow:auto;background:color-mix(in srgb,var(--text) 5%,var(--bg));border:1px solid color-mix(in srgb,var(--muted) 25%,transparent);border-radius:12px;padding:12px 14px;font-size:13px;z-index:5;display:none;backdrop-filter:blur(6px);}
.songhead{font-size:10px;letter-spacing:.12em;text-transform:uppercase;color:var(--muted);margin-bottom:8px;}
.songline{display:flex;gap:8px;padding:2px 0;line-height:1.5;}
.songline .syl{width:22px;color:var(--accent);text-align:right;font-variant-numeric:tabular-nums;flex:0 0 auto;}
.songline .sg{width:14px;color:var(--muted);flex:0 0 auto;font-weight:600;}
.songline .st{color:var(--text);}
@media(max-width:820px){
  #layer,#editor,#read,footer{padding-left:8%;padding-right:8%;}
  #song{width:180px;}
}
)__CSS__";
}

// ---------------------------------------------------------------------------
// Emit the full standalone page. Pure: Document -> complete HTML string.
// ---------------------------------------------------------------------------
inline std::string emit_writer_html(const writer::Document& doc) {
    std::ostringstream o;
    o << "<!doctype html>\n<html lang=\"en\"><head><meta charset=\"utf-8\">\n"
      << "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n"
      << "<title>Clean Writer</title>\n"
      << "<style>\n" << css_style() << "</style>\n</head>\n<body>\n"
      << "<header>\n"
      << "<div class=\"brand\">clean writer<small>distraction-free</small></div>\n"
      << "<div class=\"spacer\"></div>\n"
      << "<div class=\"group\"><button class=\"btn\" id=\"song-btn\">Rhyme</button>\n"
      << "<button class=\"btn\" id=\"read-btn\">Read</button>\n"
      << "<button class=\"btn\" id=\"tw-btn\">Typewriter</button>\n"
      << "<button class=\"btn\" id=\"export-btn\">Export .md</button></div>\n"
      << "<div id=\"themes\"></div>\n"
      << "</header>\n"
      << "<div class=\"editor-wrap\">\n"
      << "<pre id=\"layer\" aria-hidden=\"true\"></pre>\n"
      << "<textarea id=\"editor\" spellcheck=\"false\" autocomplete=\"off\" autocapitalize=\"off\"></textarea>\n"
      << "<div id=\"read\"></div>\n"
      << "<div id=\"song\"></div>\n"
      << "</div>\n"
      << "<footer><div id=\"stats\"></div><div id=\"legend\"></div></footer>\n"
      << "<script>\nconst INITIAL_TEXT=\"" << js_escape(doc.text) << "\";\n"
      << js_lexicon() << "\n" << js_themes() << "\n"
      << js_engine() << js_ui() << "\n"
      << "</script>\n</body></html>\n";
    return o.str();
}

} // namespace writer
#endif // MUSE_WRITER_EMIT_H
