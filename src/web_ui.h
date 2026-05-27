#pragma once

static const char WEB_INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8"/>
<meta name="viewport" content="width=device-width,initial-scale=1"/>
<title>ESP32 Player</title>
<style>
body{font-family:sans-serif;max-width:720px;margin:1rem auto;padding:0 1rem}
section{margin:1.5rem 0}
button,input{margin:.25rem}
ul{list-style:none;padding:0}
li{padding:.35rem 0;border-bottom:1px solid #ddd}
#plistTracks li{cursor:grab}
</style>
</head>
<body>
<h1>ESP32 MP3 Player</h1>
<section>
<h2>Tracks</h2>
<ul id="tracks"></ul>
<form id="upForm" enctype="multipart/form-data">
<input type="file" name="file" accept=".mp3,audio/mpeg" required/>
<button type="submit">Upload MP3</button>
</form>
<p id="upMsg"></p>
</section>
<section>
<h2>Playlists</h2>
<select id="plSelect"></select>
<button id="plNew">New</button>
<button id="plDel">Delete</button>
<ul id="plistTracks"></ul>
<button id="plSave">Save playlist</button>
</section>
<section>
<h2>Log</h2>
<a href="/log" download="playlog.json"><button type="button">Download playlog.json</button></a>
</section>
<script>
async function j(url,opt){const r=await fetch(url,opt);if(!r.ok)throw new Error(r.status);return r.json().catch(()=>r.text());}
async function loadTracks(){const t=await j('/tracks');const ul=document.getElementById('tracks');ul.innerHTML='';t.forEach(f=>{const li=document.createElement('li');li.textContent=f;ul.appendChild(li);});}
async function loadPlaylists(){const names=await j('/playlists');const sel=document.getElementById('plSelect');sel.innerHTML='';names.forEach(n=>{const o=document.createElement('option');o.value=n;o.textContent=n;sel.appendChild(o);});if(names.length)loadPlTracks(names[0]);}
async function loadPlTracks(name){const t=await j('/playlists/'+encodeURIComponent(name));const ul=document.getElementById('plistTracks');ul.innerHTML='';t.forEach(f=>{const li=document.createElement('li');li.textContent=f;li.draggable=true;ul.appendChild(li);});}
document.getElementById('plSelect').onchange=e=>loadPlTracks(e.target.value);
document.getElementById('plNew').onclick=async()=>{const n=prompt('Playlist name');if(!n)return;await j('/playlists/'+encodeURIComponent(n),{method:'POST',headers:{'Content-Type':'application/json'},body:'[]'});await loadPlaylists();};
document.getElementById('plDel').onclick=async()=>{const n=document.getElementById('plSelect').value;if(!n||!confirm('Delete '+n+'?'))return;await j('/playlists/'+encodeURIComponent(n),{method:'DELETE'});await loadPlaylists();};
document.getElementById('plSave').onclick=async()=>{const n=document.getElementById('plSelect').value;const tracks=[...document.querySelectorAll('#plistTracks li')].map(li=>li.textContent);await j('/playlists/'+encodeURIComponent(n),{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(tracks)});alert('Saved');};
document.getElementById('upForm').onsubmit=async e=>{e.preventDefault();const fd=new FormData(e.target);const r=await fetch('/upload',{method:'POST',body:fd});document.getElementById('upMsg').textContent=r.ok?'Uploaded':'Failed '+r.status;await loadTracks();};
loadTracks();loadPlaylists();
</script>
</body>
</html>
)rawliteral";

static const char WEB_UPLOAD_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><body>
<h1>Upload MP3</h1>
<form method="POST" action="/upload" enctype="multipart/form-data">
<input type="file" name="file" accept=".mp3"/><button>Upload</button>
</form>
<p><a href="/">Back</a></p>
</body></html>
)rawliteral";
