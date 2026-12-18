// Página que abre el celular para elegir la red y el servidor MQTT. La usan la báscula
// (wifi_setup.h) y el simulador. Pide: estado (cómo va), redes (lista), conectar (POST red, clave),
// servidor (el de ahora), buscar (Home Assistant), mqtt (POST host, puerto, usuario, clave) y
// para (POST que). Las claves nunca van en la URL y las guardadas nunca se mandan al celular.
#pragma once

static const char wifiPage[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>ajustes de la báscula</title>
<style>
*{box-sizing:border-box}
:root{color-scheme:dark}
body{margin:0;background:#000;color:#f2f2ee;font:16px/1.5 ui-monospace,Menlo,"Roboto Mono","DejaVu Sans Mono",monospace}
main{max-width:440px;margin:0 auto;padding:28px 20px 48px}
h1{font-size:22px;font-weight:400;margin:0 0 4px}
p{color:#a3a39c;margin:0 0 20px}
button,input{font:inherit;color:inherit;background:none;border:1px solid #55554f;border-radius:0;width:100%;min-height:48px;padding:10px 14px}
button{cursor:pointer;text-align:left}
:focus-visible{outline:2px solid #c8ff37;outline-offset:2px}
#list button{display:flex;gap:12px;align-items:center;border-width:0 0 1px;border-color:#2c2c29}
#list button span:first-child{flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#list small{color:#a3a39c}
.bars{display:flex;gap:3px;align-items:end;height:16px}
.bars i{width:4px;background:#2c2c29}.bars i.on{background:#c8ff37}
label{display:block;margin:0 0 16px;color:#a3a39c}
label input{margin-top:4px;color:#f2f2ee}
.main{background:#c8ff37;color:#000;border-color:#c8ff37;text-align:center;margin-bottom:12px}
.main:disabled{opacity:.5}
.quiet{border:0;color:#a3a39c;text-decoration:underline;text-underline-offset:4px}
.show{display:flex;gap:10px;align-items:center}
.show input{width:20px;min-height:20px;margin:0;accent-color:#c8ff37}
.error{color:#ff8a73;margin:0 0 16px}
.pair{display:grid;grid-template-columns:1fr 110px;gap:12px}
.next{margin-top:20px;border-top:1px solid #2c2c29;padding-top:12px}
[hidden]{display:none!important}
</style></head><body><main>
<section id="pick"><h1>elige tu red</h1><p>Solo aparecen las de 2.4 GHz, que son las que usa la báscula.</p>
<div id="list"></div><p id="busy" role="status">Buscando redes…</p>
<button class="quiet" id="again">buscar otra vez</button><button class="quiet" id="other">escribir otra red</button>
<div class="next"><button class="quiet" data-go="mqtt">configurar home assistant</button></div></section>
<form id="form" hidden><h1 id="name"></h1><p id="open" hidden>Esta red no pide contraseña.</p>
<label id="ssidBox">Nombre de la red<input id="ssid" maxlength="32" autocapitalize="none" autocorrect="off" spellcheck="false" autocomplete="off"></label>
<label id="keyBox">Contraseña<input id="key" type="password" maxlength="64" autocapitalize="none" autocorrect="off" spellcheck="false" autocomplete="off"></label>
<label class="show" id="showBox"><input type="checkbox" id="show">mostrar contraseña</label>
<div id="error" class="error" role="alert"></div>
<button class="main" id="go">conectar</button><button type="button" class="quiet" id="back">elegir otra red</button></form>
<form id="mq" hidden><h1>home assistant</h1><p>El servidor MQTT que recibe el peso, la temperatura y tus shots.</p>
<div class="pair"><label>Servidor<input id="host" maxlength="63" inputmode="url" placeholder="192.168.1.100" autocapitalize="none" autocorrect="off" spellcheck="false" autocomplete="off"></label>
<label>Puerto<input id="port" inputmode="numeric" maxlength="5" autocomplete="off"></label></div>
<button type="button" class="quiet" id="find">buscar home assistant</button><p id="found" role="status"></p>
<label>Usuario<input id="user" maxlength="64" autocapitalize="none" autocorrect="off" spellcheck="false" autocomplete="off"></label>
<label>Contraseña<input id="mkey" type="password" maxlength="96" autocapitalize="none" autocorrect="off" spellcheck="false" autocomplete="off"></label>
<label class="show"><input type="checkbox" id="mshow">mostrar contraseña</label>
<div id="merror" class="error" role="alert"></div>
<button class="main" id="mgo">conectar</button>
<div class="next"><button type="button" class="quiet" data-go="wifi">cambiar la red wifi</button></div></form>
<section id="end" hidden><h1 id="title" role="status"></h1><p id="text"></p><button class="quiet" id="more" data-go="mqtt" hidden>configurar home assistant</button></section>
</main><script>
const $=id=>document.getElementById(id);let typed=false,locked=true,chosen='',lost=0,goal='wifi',saved={};
const post=(to,data)=>fetch(to,{method:'POST',body:new URLSearchParams(data)});
const view=id=>['pick','form','mq','end'].forEach(k=>$(k).hidden=k!==id);
function ask(name,needsKey,manual){typed=manual;locked=needsKey;chosen=name;
 $('name').textContent=manual?'otra red':name;$('ssidBox').hidden=!manual;$('open').hidden=needsKey;
 $('keyBox').hidden=$('showBox').hidden=!needsKey;$('key').value='';$('error').textContent='';
 view('form');(manual?$('ssid'):needsKey?$('key'):$('go')).focus()}
async function load(again){$('busy').hidden=false;$('busy').textContent='Buscando redes…';
 try{const d=await(await fetch('redes'+(again?'?otra=1':''))).json();
  if(d.buscando)return setTimeout(load,900);
  const seen=new Map;d.redes.sort((a,b)=>b.s-a.s).forEach(r=>{if(r.n&&!seen.has(r.n))seen.set(r.n,r)});
  $('list').replaceChildren(...[...seen.values()].map(r=>{const b=document.createElement('button'),n=document.createElement('span'),l=document.createElement('small'),w=document.createElement('span');
   n.textContent=r.n;l.textContent=r.c?'':'abierta';w.className='bars';w.setAttribute('aria-hidden','true');
   [-85,-75,-65,-55].forEach((v,i)=>{const e=document.createElement('i');e.style.height=4+i*4+'px';if(r.s>v)e.className='on';w.append(e)});
   b.append(n,l,w);b.onclick=()=>ask(r.n,!!r.c,false);return b}));
  $('busy').hidden=seen.size>0;$('busy').textContent='No encontré redes. Acerca la báscula al módem y busca otra vez.'
 }catch{$('busy').textContent='Se perdió la conexión con la báscula. Vuelve a escanear el código.'}}
function say(title,text,more){$('title').textContent=title;$('text').textContent=text;$('more').hidden=!more;view('end')}
async function watch(){try{const d=await(await fetch('estado')).json();lost=0;
  if(d.paso==='probando')return setTimeout(watch,900);
  if(d.paso==='lista')return goal==='mqtt'?say('lista','La báscula ya manda sus datos a '+d.red+'. Puedes cerrar esta página.')
   :say('lista','La báscula ya está en '+d.red+'. Puedes cerrar esta página.',true);
  if(goal==='mqtt'){view('mq');$('merror').textContent=d.error==='clave'?($('user').value?'El usuario o la contraseña no son correctos.':'Este servidor pide usuario y contraseña.')
   :d.error==='lejos'?'No hay un servidor MQTT en esa dirección. Revísala, y que esté encendido.':d.error==='wifi'?'La báscula no tiene wifi. Conéctala primero.':'No se pudo conectar. Inténtalo otra vez.';return}
  view('form');$('error').textContent=d.error==='clave'?'La contraseña no es correcta. Escríbela otra vez.':d.error==='lejos'?'No encuentro esa red. Revisa el nombre o acerca la báscula al módem.':'No se pudo conectar. Inténtalo otra vez.';
  if(locked)$('key').focus()
 }catch{if(++lost<4)return setTimeout(watch,1200);say('mira la báscula','Tu celular salió de su red. En la pantalla de la báscula verás si se conectó.')}}
$('form').onsubmit=async e=>{e.preventDefault();const name=typed?$('ssid').value:chosen,key=$('keyBox').hidden?'':$('key').value;
 if(!name)return $('error').textContent='Escribe el nombre de la red.';
 if((!typed||key)&&locked&&key.length<8)return $('error').textContent='La contraseña tiene al menos 8 caracteres.';
 $('error').textContent='';$('go').disabled=true;
 try{const r=await post('conectar',{red:name,clave:key});
  if(!r.ok)throw 0;lost=0;goal='wifi';say('conectando…','La báscula está probando '+name+'. Tarda unos segundos.');setTimeout(watch,900)
 }catch{$('error').textContent='No pude hablar con la báscula. Revisa que sigas en su red.'}$('go').disabled=false};
$('show').onchange=e=>$('key').type=e.target.checked?'text':'password';
$('back').onclick=()=>view('pick');$('again').onclick=()=>load(true);$('other').onclick=()=>ask('',true,true);
// La guardada solo sirve para el mismo servidor y usuario
const keep=()=>saved.clave&&$('host').value.trim()===saved.host&&$('user').value===saved.usuario;
const hint=()=>$('mkey').placeholder=keep()?'la guardada':'';
async function server(){view('mq');$('merror').textContent=$('found').textContent='';
 try{saved=await(await fetch('servidor')).json();$('host').value=saved.host;$('port').value=saved.puerto;$('user').value=saved.usuario;$('mkey').value='';hint()}
 catch{$('merror').textContent='Se perdió la conexión con la báscula. Vuelve a escanear el código.'}}
function open(to){goal=to;to==='mqtt'?server():(view('pick'),load())}
document.querySelectorAll('[data-go]').forEach(b=>b.onclick=()=>{post('para',{que:b.dataset.go}).catch(()=>{});open(b.dataset.go)});
$('host').oninput=$('user').oninput=hint;$('mshow').onchange=e=>$('mkey').type=e.target.checked?'text':'password';
$('find').onclick=async()=>{$('find').disabled=true;$('found').textContent='Buscando…';
 try{const d=await(await fetch('buscar')).json();if(d.ip){$('host').value=d.ip;hint()}
  $('found').textContent=d.ip?'Encontré Home Assistant en '+d.ip+'.':'No lo encontré. Escribe su dirección.'}
 catch{$('found').textContent='No pude hablar con la báscula. Revisa que sigas en su red.'}$('find').disabled=false};
$('mq').onsubmit=async e=>{e.preventDefault();const host=$('host').value.trim(),port=$('port').value.trim(),say2=t=>$('merror').textContent=t;
 if(!/^[a-z0-9.-]+$/i.test(host))return say2('Escribe solo la dirección, como 192.168.1.100, sin http://.');
 if(!/^\d+$/.test(port)||port<1||port>65535)return say2('El puerto es un número; casi siempre 1883.');
 if($('mkey').value&&!$('user').value)return say2('Escribe también el usuario.');
 if($('user').value&&!$('mkey').value&&!keep())return say2('Escribe la contraseña de ese usuario.');
 say2('');$('mgo').disabled=true;
 try{const r=await post('mqtt',{host,puerto:port,usuario:$('user').value,clave:$('mkey').value});
  if(!r.ok)throw 0;lost=0;goal='mqtt';say('conectando…','La báscula está probando '+host+'. Tarda unos segundos.');setTimeout(watch,900)
 }catch{say2('No pude hablar con la báscula. Revisa que sigas en su red.')}$('mgo').disabled=false};
fetch('estado').then(r=>r.json()).then(d=>open(d.para)).catch(()=>open('wifi'))
</script></body></html>)HTML";

// El nombre de una red lo pone cualquiera: se escapa para que no rompa el JSON
static String wifiJsonText(const char *text) {
  String out = "\"";
  for (; *text; text++) {
    char code[8];
    unsigned char c = *text;
    if (c < 32 || c == '"' || c == '\\') {
      snprintf(code, sizeof(code), "\\u%04x", c);
      out += code;
    } else {
      out += (char)c;
    }
  }
  return out + "\"";
}

static String wifiNetworkJson(const char *name, int strength, bool locked) {
  return String("{\"n\":") + wifiJsonText(name) + ",\"s\":" + String(strength) + ",\"c\":" + (locked ? "1" : "0") + "}";
}

static String wifiStatusJson() {
  const char *step = netStep == NET_TRYING ? "probando" : (netStep == NET_DONE ? "lista" : (netStep == NET_FAILED ? "mal" : "elige"));
  const char *error = netError == NET_BAD_KEY ? "clave" : (netError == NET_NOT_FOUND ? "lejos" : (netError == NET_NO_WIFI ? "wifi" : ""));
  return String("{\"paso\":\"") + step + "\",\"error\":\"" + error + "\",\"para\":\"" + (netGoal == GOAL_MQTT ? "mqtt" : "wifi") + "\",\"red\":" + wifiJsonText(netTrying) + "}";
}

// De la clave solo se dice si hay una guardada
static String brokerJson() {
  return String("{\"host\":") + wifiJsonText(broker.host) + ",\"puerto\":" + String(broker.port) + ",\"usuario\":" +
         wifiJsonText(broker.user) + ",\"clave\":" + (*broker.user && *broker.key ? "true" : "false") + "}";
}

// Lo que escribió el celular, a brokerTry. Sin clave, la guardada sigue solo con el mismo servidor y usuario
static bool readBroker(const char *host, const char *port, const char *user, const char *key) {
  int number = atoi(port);
  if (!*host || strlen(host) >= sizeof(broker.host) || strspn(host, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") != strlen(host)) return false;
  if (number < 1 || number > 65535 || strlen(user) >= sizeof(broker.user) || strlen(key) >= sizeof(broker.key)) return false;
  if (*user && !*key && !strcmp(host, broker.host) && !strcmp(user, broker.user)) key = broker.key;
  strcpy(brokerTry.host, host);
  brokerTry.port = number;
  strcpy(brokerTry.user, user);
  strcpy(brokerTry.key, *user ? key : "");
  strcpy(netTrying, host);
  return true;
}
