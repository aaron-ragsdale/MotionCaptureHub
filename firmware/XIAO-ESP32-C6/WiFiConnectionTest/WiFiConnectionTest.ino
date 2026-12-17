#include <WiFi.h>
#include <WebServer.h>

WebServer server(80);
const bool EXTERNAL_ANTENNA = false;
const char* ssid = "MotionCaptureHub";
const char* password = "MotionTest123";

void setup() {
  Serial.begin(115200);
  pinMode(3, OUTPUT);
  digitalWrite(3, LOW);
  pinMode(14, OUTPUT);
  digitalWrite(14, EXTERNAL_ANTENNA ? HIGH : LOW);

  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(ssid, password, 6)) {
    Serial.println("Wi-Fi AP failed");
    return;
  }
  Serial.println(WiFi.softAPIP());
  server.on("/", []() {
    server.send(200, "text/html", R"HTML(
<!doctype html><html><head><meta name="viewport" content="width=device-width,initial-scale=1">
<style>body{font:18px system-ui;background:#f4f7f8;color:#172b34;padding:24px}main{max-width:500px;margin:auto;background:white;padding:24px;border-radius:16px}#status{font-weight:bold}</style></head>
<body><main><small>OPENSPORTSSENSE</small><h1>MotionCaptureHub</h1><p id="status">Connecting...</p><p id="details"></p><p id="counts"></p></main>
<script>
let ok=0,failed=0;
async function poll(){
const start=performance.now(),c=new AbortController(),timer=setTimeout(()=>c.abort(),2000);
try{const r=await fetch('/status',{cache:'no-store',signal:c.signal});if(!r.ok)throw Error();const s=await r.json();ok++;document.querySelector('#status').textContent='Connected';document.querySelector('#status').style.color='#087a59';document.querySelector('#details').textContent='Antenna: '+s.antenna+' | Uptime: '+s.uptime+' s | Round trip: '+Math.round(performance.now()-start)+' ms';}
catch(e){failed++;document.querySelector('#status').textContent='No response';document.querySelector('#status').style.color='#a34c13';}
finally{clearTimeout(timer);document.querySelector('#counts').textContent='Successful: '+ok+' | Failed: '+failed;setTimeout(poll,1000);}
}poll();
</script></body></html>
)HTML");
  });
  server.on("/status", []() {
    String json = String("{\"uptime\":") + String(millis()/1000) + ",\"antenna\":\"" + (EXTERNAL_ANTENNA ? "external" : "internal") + "\"}";
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", json);
  });
  server.begin();
}
void loop() {
  server.handleClient();
  delay(2);
}
