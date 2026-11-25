#ifndef ROBOT_WEB_PAGE_H
#define ROBOT_WEB_PAGE_H
#include <Arduino.h>
const char WEB_PAGE[] PROGMEM=R"WEB(<!doctype html>
<html lang="vi"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Robot 6DOF · CAN</title>
<style>
:root{font:16px system-ui;color:#e7eef8;background:#101924}body{max-width:980px;margin:auto;padding:24px}h1{font-size:28px}small,p{color:#b6c8db}header{display:flex;justify-content:space-between;align-items:center;gap:10px}.card{background:#1b2a3b;padding:18px;border-radius:12px;margin:16px 0}button{font:700 17px system-ui;padding:18px;border:0;border-radius:10px;cursor:pointer}#stop{background:#db3046;color:white;width:100%;font-size:25px;min-height:90px}#ready{background:#bce2fb;color:#10263b;margin-top:14px}button:disabled{opacity:.4;cursor:not-allowed}#link{padding:8px;border-radius:8px;background:#872b35}table{border-collapse:collapse;width:100%}th,td{text-align:left;padding:12px;border-bottom:1px solid #3b4a5b}.scroll{overflow-x:auto}.good{color:#8cf0b1}.bad{color:#ff8d9a}code{white-space:pre-wrap;word-break:break-word}#action{min-height:24px}@media(max-width:600px){body{padding:12px}header{display:block}th,td{padding:8px;font-size:14px}}
</style>
<header><div><small>MASTER ESP32-S3 / SLAVE UNO</small><h1>Robot 6DOF · CAN</h1></div><span id="link">Chưa kết nối</span></header>
<div class="card"><button id="stop" disabled>DỪNG KHẨN CẤP</button><p id="action" role="status" aria-live="polite">Đang kết nối WebSocket…</p>
<small>Dừng nhận mục tiêu mới và giữ góc PWM cuối trên slave. Nút web phụ thuộc Wi-Fi/CAN và không cắt nguồn servo.</small>
<br><button id="ready" disabled>Cho phép master gửi lại</button><p>Chế độ test tự bắt đầu một lần sau khi đủ HOME và CAN. Sau dừng/lỗi: khắc phục rồi bấm cho phép master; không tự chạy lại.</p></div>
<div class="card"><div id="summary">Chưa có dữ liệu</div><p id="state"></p><div id="frame"></div></div>
<div class="card scroll"><table><thead><tr><th>Encoder</th><th>Raw / góc tuyệt đối</th><th>Nam châm</th><th>Khớp</th><th>Mục tiêu master</th><th>PWM slave*</th></tr></thead><tbody id="rows"></tbody></table>
<p>* Góc lệnh PWM do Uno báo về, không phải góc đo thực của slave. Dấu — nghĩa là chưa có dữ liệu mới.</p></div>
<script>
let ws,last=0,lastData=null,requestedStop=false;const $=id=>document.getElementById(id);const joints=[0,1,3,4,5,6,7];
const names=['OK','I2C_ERR','NO_MAG','MAG_WEAK','MAG_STRONG'];
for(let i=0;i<7;i++)$('rows').insertAdjacentHTML('beforeend',`<tr><td>E${i+1}</td><td id="raw${i}">—</td><td id="mag${i}">—</td><td>${i===1?'J1 / J2':'J'+joints[i]}</td><td id="goal${i}">—</td><td id="slave${i}">—</td></tr>`);
function stale(){ $('link').textContent='MẤT KẾT NỐI / DỮ LIỆU CŨ';$('link').style.background='#872b35';$('ready').disabled=true;$('stop').disabled=!ws||ws.readyState!==1;$('state').textContent='Không xác nhận được trạng thái hiện tại của slave.';if(requestedStop)$('action').textContent='Mất liên lạc: chưa xác nhận trạng thái dừng hiện tại.';for(let i=0;i<7;i++){ $('goal'+i).textContent='—';$('slave'+i).textContent='—';$('raw'+i).textContent='—';$('mag'+i).textContent='—';}}
function render(d){last=Date.now();lastData=d;$('link').textContent='WebSocket đang cập nhật';$('link').style.background='#246745';$('stop').disabled=false;$('ready').disabled=!d.masterStop||d.armed||!d.calibrated||!d.sensorFresh||!d.slaveFresh||!d.slaveReady||!d.valid.every(x=>x===0);
$('summary').textContent=`Master: ${d.mode} · CAN slave: ${d.slaveFresh?'đang liên lạc':'mất / chưa có'} · lỗi CAN: ${d.canError}`;
$('state').textContent=`Slave: ${d.slaveFresh?(d.armed?'ĐÃ CHO PHÉP':'ĐANG KHÓA'):'KHÔNG XÁC NHẬN'} · mã lý do ${d.reason} · zero ${d.zeroCount}/50 · ${d.autoPending?'CHỜ TỰ KHỞI ĐỘNG':d.homeHold?'GIỮ HOME 3 GIÂY':d.masterStop?'ĐANG KHÓA':'ĐANG THEO GÓC'}`;
$('frame').textContent='Lệnh master gần nhất: '+d.command;
if(requestedStop){$('action').textContent=d.slaveFresh&&!d.armed&&d.masterStop?'Slave đã báo KHÓA.': 'Đã yêu cầu dừng; đang chờ slave xác nhận khóa.';}
for(let i=0;i<7;i++){let j=joints[i];$('raw'+i).textContent=d.sensorFresh&&d.valid[i]!==1?`${d.raw[i]} / ${(d.raw[i]*360/4096).toFixed(2)}°`:'—';$('mag'+i).textContent=d.sensorFresh?(names[d.valid[i]]||'ERR'):'—';$('mag'+i).className=d.valid[i]===0?'good':'bad';$('goal'+i).textContent=d.calibrated&&d.sensorFresh&&d.valid.every(x=>x===0)?d.target[j]+'°':'—';$('slave'+i).textContent=d.slaveFresh&&d.anglesFresh?d.slave[j]+'°':'—';}}
function connect(){ws=new WebSocket('ws://'+location.hostname+':81/');ws.onmessage=e=>{try{let d=JSON.parse(e.data);if(d.type==='state')render(d);else if(d.type==='action')$('action').textContent=d.message;}catch{}};ws.onclose=()=>{stale();setTimeout(connect,1500)};ws.onerror=()=>ws.close();}
$('stop').onclick=()=>{if(ws&&ws.readyState===1){requestedStop=true;ws.send('STOP');$('action').textContent='Đã gửi yêu cầu; chưa xác nhận slave dừng.';}};
$('ready').onclick=()=>{if(ws&&ws.readyState===1){requestedStop=false;ws.send('PREPARE');$('action').textContent='Đang kiểm tra cảm biến và kết nối…';}};
setInterval(()=>{if(Date.now()-last>1500)stale()},250);connect();
</script></html>)WEB";
#endif
