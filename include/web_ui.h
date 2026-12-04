#pragma once

const char WEB_UI_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32 Weather Station</title>
<style>
  :root{--bg:#0f172a;--card:#1e293b;--text:#f1f5f9;--muted:#94a3b8;--ok:#4ade80;--err:#f87171}
  body{font-family:system-ui,-apple-system,sans-serif;background:var(--bg);color:var(--text);margin:0;padding:16px}
  .wrap{max-width:780px;margin:0 auto}
  h1{font-size:1.3rem;margin:0 0 4px;display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap}
  .right{display:flex;align-items:center;gap:8px}
  .sub{color:var(--muted);font-size:.84rem;margin-bottom:14px}
  .grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(165px,1fr));gap:10px;margin-bottom:12px}
  .card{background:var(--card);border-radius:10px;padding:12px 14px}
  .lbl{color:var(--muted);font-size:.76rem;text-transform:uppercase;letter-spacing:.04em}
  .val{font-size:1.42rem;font-weight:700;margin-top:4px}
  .unit{font-size:.88rem;font-weight:400;color:var(--muted)}
  .badge{font-size:.75rem;padding:4px 9px;border-radius:99px;background:#334155}
  .ok{color:var(--ok)} .err{color:var(--err)}
  .btns{display:flex;flex-wrap:wrap;gap:8px;margin-bottom:12px}
  button,a.btn{background:#2563eb;color:#fff;border:0;border-radius:8px;padding:8px 13px;font-size:.86rem;cursor:pointer;text-decoration:none;display:inline-block}
  button.sec{background:#334155} button.sleep{background:#059669} button.warn{background:#b45309} button.danger{background:#b91c1c}
  details{background:var(--card);border-radius:10px;padding:10px 14px;margin-bottom:12px}
  summary{cursor:pointer;font-weight:600;font-size:.92rem}
  .form{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:10px;margin-top:12px}
  label{display:block;font-size:.78rem;color:var(--muted);margin-bottom:3px}
  input{width:100%;box-sizing:border-box;background:#0f172a;color:var(--text);border:1px solid #334155;border-radius:6px;padding:7px 9px;font-size:.86rem}
  pre{background:#020617;color:#cbd5e1;padding:12px;border-radius:10px;font-size:.77rem;overflow-x:auto;max-height:220px;line-height:1.45;margin:0}
</style>
</head>
<body>
<div class="wrap">
  <h1>
    <span id="dname">Weather Station</span>
    <span class="right">
      <button class="sec" style="padding:4px 10px;font-size:.78rem" onclick="toggleLang()" id="lang_btn">PL / EN</button>
      <span class="badge" id="mqtt_st">MQTT: ...</span>
    </span>
  </h1>
  <div class="sub">
    <span data-t="sub_mode">Service Mode (Web/OTA)</span> &bull;
    <span data-t="alt_lbl">Altitude</span>: <span id="alt">-</span> m &bull;
    IP: <span id="ip">-</span> &bull;
    mDNS: <span id="mdns">-</span> &bull;
    RSSI: <span id="rssi">-</span> dBm
  </div>

  <div class="grid">
    <div class="card"><div class="lbl" data-t="temp">Temperature</div><div class="val"><span id="temp">--</span> <span class="unit">&deg;C</span></div></div>
    <div class="card"><div class="lbl" data-t="hum">Humidity</div><div class="val"><span id="hum">--</span> <span class="unit">%</span></div></div>
    <div class="card"><div class="lbl" data-t="press">Pressure (Sea)</div><div class="val"><span id="press">--</span> <span class="unit">hPa</span></div></div>
    <div class="card"><div class="lbl" data-t="dew">Dew Point</div><div class="val"><span id="dew">--</span> <span class="unit">&deg;C</span></div></div>
    <div class="card"><div class="lbl" data-t="trend">Trend (3h)</div><div class="val" style="font-size:1rem" id="trend">--</div></div>
    <div class="card"><div class="lbl" data-t="comf">Air Comfort</div><div class="val" style="font-size:1rem" id="comf">--</div></div>
  </div>

  <div class="card" style="margin-bottom:12px;font-size:.84rem;color:var(--muted)">
    <span data-t="praw">Local pressure</span>: <b style="color:var(--text)" id="praw">--</b> hPa &bull;
    <span data-t="offs">Temp offset</span>: <b style="color:var(--text)" id="offs">--</b> &deg;C &bull;
    <span data-t="intv">Sleep interval</span>: <b style="color:var(--text)" id="intv">-</b> min &bull;
    <span data-t="up">Uptime</span>: <b style="color:var(--text)" id="up">-</b>
  </div>

  <div class="btns">
    <button onclick="act('/api/measure')" data-t="btn_meas">Force Measure</button>
    <button class="sleep" onclick="if(confirm(t('cfm_sleep'))) act('/api/sleep')" data-t="btn_sleep">Back to Deep Sleep</button>
    <a class="btn sec" href="/update" data-t="btn_ota">OTA Update (.bin)</a>
    <button class="danger" onclick="if(confirm(t('cfm_rst'))) act('/api/restart')" data-t="btn_rst">Restart</button>
  </div>

  <details>
    <summary data-t="cfg_title">MQTT &amp; Station Settings</summary>
    <div class="form">
      <div><label data-t="f_host">MQTT Broker IP</label><input id="f_host"></div>
      <div><label data-t="f_port">MQTT Port</label><input id="f_port" type="number"></div>
      <div><label data-t="f_user">MQTT Username</label><input id="f_user"></div>
      <div><label data-t="f_pass">MQTT Password (empty = keep)</label><input id="f_pass" type="password" placeholder="********"></div>
      <div><label data-t="f_name">HA Device Name</label><input id="f_name"></div>
      <div><label data-t="f_alt">Altitude [m]</label><input id="f_alt" type="number" step="1"></div>
      <div><label data-t="f_int">Interval [1-60 min]</label><input id="f_int" type="number" min="1" max="60"></div>
      <div><label data-t="f_off">Temp Offset [-5..5 °C]</label><input id="f_off" type="number" min="-5" max="5" step="0.1"></div>
    </div>
    <div class="btns" style="margin-top:12px;margin-bottom:0">
      <button onclick="saveSettings()" data-t="btn_save">Save Settings</button>
      <button class="warn" onclick="if(confirm(t('cfm_ap'))) act('/api/portal')" data-t="btn_ap">Change Wi-Fi (AP Portal)</button>
      <span id="save_msg" style="align-self:center;font-size:.84rem;color:var(--ok)"></span>
    </div>
  </details>

  <div class="lbl" style="margin-bottom:6px" data-t="logs_lbl">Recent Events (WebLog)</div>
  <pre id="logs">Loading...</pre>
</div>
<script>
const I18N={
  en:{sub_mode:"Service Mode (Web/OTA)",alt_lbl:"Altitude",temp:"Temperature",hum:"Humidity",press:"Pressure (Sea)",
      dew:"Dew Point",trend:"Trend (3h)",comf:"Air Comfort",praw:"Local pressure",offs:"Temp offset",
      intv:"Sleep interval",up:"Uptime",btn_meas:"Force Measure",btn_sleep:"Back to Deep Sleep",
      btn_ota:"OTA Update (.bin)",btn_rst:"Restart",cfg_title:"MQTT & Station Settings",
      f_host:"MQTT Broker IP",f_port:"MQTT Port",f_user:"MQTT Username",f_pass:"MQTT Password (empty = keep)",
      f_name:"HA Device Name",f_alt:"Altitude [m]",f_int:"Interval [1-60 min]",f_off:"Temp Offset [-5..5 °C]",
      btn_save:"Save Settings",btn_ap:"Change Wi-Fi (AP Portal)",logs_lbl:"Recent Events (WebLog)",
      mqtt_on:"MQTT: Connected",mqtt_off:"MQTT: Disconnected",saved:"Saved! Reconnecting...",
      cfm_sleep:"Exit service mode and enter Deep Sleep?",cfm_ap:"Start Wi-Fi AP Config Portal?",cfm_rst:"Restart device?"},
  pl:{sub_mode:"Tryb serwisowy (WWW/OTA)",alt_lbl:"Wysokość",temp:"Temperatura",hum:"Wilgotność",press:"Ciśnienie (morze)",
      dew:"Punkt rosy",trend:"Tendencja (3h)",comf:"Komfort w domu",praw:"Ciśnienie lokalne",offs:"Offset temp",
      intv:"Interwał snu",up:"Czas pracy",btn_meas:"Wymuś pomiar",btn_sleep:"Wróć do Deep Sleep",
      btn_ota:"Aktualizacja OTA (.bin)",btn_rst:"Restart",cfg_title:"Ustawienia MQTT i Stacji",
      f_host:"Adres IP Brokera MQTT",f_port:"Port MQTT",f_user:"Użytkownik MQTT",f_pass:"Hasło MQTT (puste = bez zmian)",
      f_name:"Nazwa urządzenia w HA",f_alt:"Wysokość n.p.m. [m]",f_int:"Interwał [1-60 min]",f_off:"Korekta temp [-5..5 °C]",
      btn_save:"Zapisz ustawienia",btn_ap:"Zmień Wi-Fi (Portal AP)",logs_lbl:"Ostatnie zdarzenia (WebLog)",
      mqtt_on:"MQTT: Połączono",mqtt_off:"MQTT: Rozłączono",saved:"Zapisano! Odświeżam MQTT...",
      cfm_sleep:"Wyłączyć tryb serwisowy i wrócić do Deep Sleep?",cfm_ap:"Uruchomić portal konfiguracji Wi-Fi?",cfm_rst:"Zrestartować urządzenie?"}
};
let curLang='en', formLoaded=false;
function t(k){return (I18N[curLang]||I18N.en)[k]||k;}
function applyLang(){
  document.querySelectorAll('[data-t]').forEach(el=>el.textContent=t(el.dataset.t));
  document.getElementById('lang_btn').textContent = curLang==='pl' ? 'Język: PL' : 'Lang: EN';
}
async function refresh(){
  try{
    const r = await fetch('/api/data');
    const d = await r.json();
    curLang = d.lang_pl ? 'pl' : 'en';
    applyLang();
    document.getElementById('dname').textContent = d.dev_name;
    document.getElementById('alt').textContent = d.altitude;
    document.getElementById('ip').textContent = d.ip;
    document.getElementById('mdns').textContent = d.mdns;
    document.getElementById('rssi').textContent = d.rssi;
    document.getElementById('temp').textContent = d.temp.toFixed(1);
    document.getElementById('hum').textContent = d.hum.toFixed(1);
    document.getElementById('press').textContent = d.press_sea.toFixed(1);
    document.getElementById('dew').textContent = d.dew_point.toFixed(1);
    document.getElementById('trend').textContent = d.trend;
    document.getElementById('comf').textContent = d.comfort;
    document.getElementById('praw').textContent = d.press_raw.toFixed(1);
    document.getElementById('offs').textContent = d.temp_offset.toFixed(1);
    document.getElementById('intv').textContent = d.interval_min;
    document.getElementById('up').textContent = d.uptime_str;
    const ms = document.getElementById('mqtt_st');
    ms.textContent = d.mqtt_ok ? t('mqtt_on') : t('mqtt_off');
    ms.className = 'badge ' + (d.mqtt_ok ? 'ok' : 'err');
    document.getElementById('logs').textContent = d.logs.join('\n');
    if(!formLoaded){
      document.getElementById('f_host').value = d.mqtt_host;
      document.getElementById('f_port').value = d.mqtt_port;
      document.getElementById('f_user').value = d.mqtt_user;
      document.getElementById('f_name').value = d.dev_name;
      document.getElementById('f_alt').value  = d.altitude;
      document.getElementById('f_int').value  = d.interval_min;
      document.getElementById('f_off').value  = d.temp_offset;
      formLoaded = true;
    }
  }catch(e){}
}
async function act(url){
  await fetch(url,{method:'POST'});
  setTimeout(refresh, 700);
}
async function toggleLang(){
  await fetch('/api/lang',{method:'POST'});
  setTimeout(refresh, 400);
}
async function saveSettings(){
  const body = {
    mqtt_host: document.getElementById('f_host').value.trim(),
    mqtt_port: document.getElementById('f_port').value.trim(),
    mqtt_user: document.getElementById('f_user').value.trim(),
    mqtt_pass: document.getElementById('f_pass').value,
    dev_name:  document.getElementById('f_name').value.trim(),
    altitude:  parseFloat(document.getElementById('f_alt').value)||0,
    interval:  parseInt(document.getElementById('f_int').value)||3,
    offset:    parseFloat(document.getElementById('f_off').value)||0
  };
  await fetch('/api/settings',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});
  document.getElementById('f_pass').value='';
  document.getElementById('save_msg').textContent = t('saved');
  setTimeout(()=>{document.getElementById('save_msg').textContent=''; refresh();}, 1500);
}
refresh();
setInterval(refresh, 3000);
</script>
</body>
</html>
)rawliteral";