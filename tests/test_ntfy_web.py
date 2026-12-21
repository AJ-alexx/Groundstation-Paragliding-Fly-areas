import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class NtfyWebTest(unittest.TestCase):
    def test_ntfy_payload_auth_and_secret_preservation(self):
        source = (ROOT / "www/app.js").read_text()
        functions = source[source.index("const NTFY_FIELDS"):source.index("const DISPLAY_FIELDS")]
        send = source[source.index("function send(obj)"):source.index("function setConnected")]
        script = r"""
const assert = require('node:assert/strict');
let save;
const fields = {
  ntfyEnabled: {checked:true,type:'checkbox'},
  ntfyFavoritesEnabled: {checked:true,type:'checkbox'},
  ntfyServer: {value:'https://ntfy.sh/'},
  ntfyTopic: {value:'meine-station'}, ntfyToken: {value:''},
  ntfyClearToken: {checked:false,type:'checkbox'},
  saveNtfyBtn:{addEventListener: (_,fn)=>save=fn},
};
const $ = id => fields[id];
const readField = id => fields[id].type === 'checkbox' ? fields[id].checked : fields[id].value;
const writeField=(id,value)=>{
  if(fields[id].type==='checkbox')fields[id].checked=value;
  else fields[id].value=value;
};
const setText=()=>{};
const errors=[],messages=[];
let connected=true;
const unlocked=()=>true,openAuth=()=>assert.fail();
const toast=message=>errors.push(message),state={config:null};
const auth={token:'session-token'},WebSocket={OPEN:1};
const ws={readyState:1,send:text=>messages.push(JSON.parse(text))};
SOURCE
save();
assert.equal(messages[0].cmd,'save_ntfy');
assert.equal(messages[0].auth,'session-token');
assert.equal(messages[0].ntfyFavoritesEnabled,true);
assert.equal(messages[0].ntfyServer,'https://ntfy.sh');
assert.equal(messages[0].ntfyToken,'');
assert.equal(messages[0].ntfyClearToken,false);
fields.ntfyToken.value='tk_example';
save();
assert.equal(messages[1].ntfyToken,'tk_example');
fields.ntfyServer.value='http://ntfy.sh';
save();
assert.equal(messages.length,2);
fields.ntfyServer.value='https://ntfy.sh';
fields.ntfyTopic.value='topic/other';
save();
assert.equal(messages.length,2);
assert.equal(errors.length,2);
const restored=ntfyPayload({ntfyEnabled:false,ntfyServer:'https://ntfy.sh',
  ntfyTopic:'',ntfyToken:''});
assert.equal(restored.ntfyClearToken,true);
assert.equal(restored.ntfyFavoritesEnabled,true);
fields.ntfyTopic.value='meine-station';
state.config={ntfyEnabled:true,ntfyFavoritesEnabled:true,ntfyServer:'https://ntfy.sh',ntfyTopic:'meine-station'};
save();
fields.ntfyTopic.value='noch-nicht-gespeichert';
onNtfyConfig({ntfyEnabled:true,ntfyServer:'https://ntfy.sh',ntfyTopic:'meine-station',
  ntfyToken:'tk_example',ntfyTokenSet:true});
assert.equal(fields.ntfyTopic.value,'noch-nicht-gespeichert');
fields.ntfyTopic.value='meine-station';
save();
onNtfyConfig({ntfyEnabled:true,ntfyServer:'https://ntfy.sh',ntfyTopic:'meine-station',
  ntfyToken:'tk_example',ntfyTokenSet:true});
assert.equal(fields.ntfyToken.value,'');
assert.equal(ntfyDirty(),false);
"""
        subprocess.run(["node", "-e", script.replace("SOURCE", functions+"\n"+send)], check=True)
