let devicesLoaded = false;
let sensorsLoaded = false;

function toggleSubmenu() {
  const sub = document.getElementById('configSubmenu');
  if (sub) sub.classList.toggle('open');
}

function showPage(pageId, el) {
  // Ukryj wszystkie podstrony
  const pages = document.querySelectorAll('.page');
  pages.forEach(p => p.classList.remove('active-page'));

  // Usuń podświetlenie z menu
  const items = document.querySelectorAll('.menu-item, .submenu-item');
  items.forEach(m => m.classList.remove('active'));

  // Pokaż wybraną podstronę
  const target = document.getElementById('page-' + pageId);
  if (target) {
    target.classList.add('active-page');
  } else {
    alert('Nie znaleziono sekcji: page-' + pageId);
  }

  if (el) el.classList.add('active');
  refreshData();

  
}

async function refreshData() {
  try {
    const res = await fetch('/api/all');
    if (!res.ok) return;
    const data = await res.json();
    const c = data.calculated;

    // Załaduj formularz konfiguracji 7 urządzeń (tylko raz po otwarciu lub po zapisie)
    if (!devicesLoaded && data.devices) {
      if (data.sdongle_ip && document.getElementById('sdIp')) {
        document.getElementById('sdIp').value = data.sdongle_ip;
        document.getElementById('sdPort').value = data.sdongle_port;
        document.getElementById('sdId').value = data.sdongle_id;
        document.getElementById('sdActive').value = data.sdongle_active ? 'true' : 'false';
      }
      if (data.slave_port !== undefined && document.getElementById('slPort')) {
        document.getElementById('slPort').value = data.slave_port;
        document.getElementById('slClients').value = data.slave_clients;
        document.getElementById('slActive').value = data.slave_active ? 'true' : 'false';
      }
          if (data.net_ssid && document.getElementById('netSsid')) {
      document.getElementById('netApMode').value = data.net_ap_mode ? 'true' : 'false';
      document.getElementById('netMdns').value = data.net_mdns || 'smartbridge';
      document.getElementById('netPort').value = data.net_port || 80;
      document.getElementById('netSsid').value = data.net_ssid;
      document.getElementById('netDhcp').value = data.net_dhcp ? 'true' : 'false';
      document.getElementById('netIp').value = data.net_ip;
      document.getElementById('netSn').value = data.net_sn || '255.255.255.0';
      document.getElementById('netGw').value = data.net_gw || '192.168.1.1';
      document.getElementById('netDns1').value = data.net_dns1 || '192.168.1.1';
    }
      if (data.wdt_enabled !== undefined && document.getElementById('wdtEnabled')) {
        document.getElementById('wdtEnabled').value = data.wdt_enabled ? 'true' : 'false';
      }
      renderDevicesConfig(data.devices);
      devicesLoaded = true;
    }

let invRows = '', batRows = '', mtrRows = '';
    const f1 = v => v !== undefined ? Number(v).toFixed(1) : '-', f2 = v => v !== undefined ? Number(v).toFixed(2) : '-';
    const fmtT = ts => ts > 86400 ? new Date(ts * 1000).toLocaleTimeString('pl-PL', {hour:'2-digit', minute:'2-digit'}) : '-';
    for (const d of data.devices) {
      if (!d.active) continue;
      const errTxt = d.errors > 0 ? ` <small style="color:orange">(${d.errors} err)</small>` : '';
      const st = d.last_age >= 0 && d.last_age < 120 ? '<b style="color:green">OK</b>' : '<b style="color:red">WAIT</b>';
      const ageTxt = d.last_age < 0 ? '-' : `${d.last_age} s`;
      if (d.type === 1) invRows += `<tr><td>${d.index}</td><td>${d.id}</td><td><b>${d.name}</b></td><td>${d.model||'-'}</td><td>${ageTxt}</td><td>${st}</td><td>0x${(d.status_fw||0).toString(16)}</td><td>${f1(d.p_dc1)} / ${f1(d.p_dc2)}</td><td>${d.p_ac||0}</td><td>${f2(d.en_gen)} / ${f2(d.en_day)}</td><td>${f1(d.u_pv1)}V ${f2(d.i_pv1)}A / ${f1(d.u_pv2)}V ${f2(d.i_pv2)}A</td><td>${f1(d.v_l1)}/${f1(d.v_l2)}/${f1(d.v_l3)}</td><td>${f2(d.i_l1)}/${f2(d.i_l2)}/${f2(d.i_l3)}</td><td>${fmtT(d.tm_start)} / ${fmtT(d.tm_stop)}</td><td>${f1(d.temp)}°C</td></tr>`;
      if (d.type === 5) batRows += `<tr><td>${d.index}</td><td>${d.id}</td><td><b>${d.name}</b></td><td>${ageTxt}</td><td>${st}</td><td>${d.bat_stat||'-'}</td><td>${f1(d.bat_soc)}%</td><td>${d.bat_p||0} W</td><td>${f1(d.bat_v)} V</td><td>${f1(d.bat_i)} A</td><td>${f1(d.bat_t)}°C</td><td>${f2(d.bat_ch_day)} / ${f2(d.bat_dis_day)}</td></tr>`;
      if (d.type === 2) mtrRows += `<tr><td>${d.index}</td><td>${d.id}</td><td><b>${d.name}</b></td><td>${ageTxt}</td><td>${st}</td><td>${d.mtr_p||0} W</td><td>${d.mtr_p1||0}/${d.mtr_p2||0}/${d.mtr_p3||0}</td><td>${f1(d.mtr_v1)}/${f1(d.mtr_v2)}/${f1(d.mtr_v3)}</td><td>${f2(d.mtr_i1)}/${f2(d.mtr_i2)}/${f2(d.mtr_i3)}</td><td>${d.mtr_q||0}</td><td>${f2(d.mtr_imp)} / ${f2(d.mtr_exp)}</td><td>${f2(d.mtr_hz)}</td></tr>`;
      if (d.type === 3) {
        if (document.getElementById('sdAge')) document.getElementById('sdAge').innerText = ageTxt;
        if (document.getElementById('sdStatus')) document.getElementById('sdStatus').innerHTML = st;
      }
    }
    if (document.getElementById('invertersTable')) document.getElementById('invertersTable').innerHTML = invRows || '<tr><td colspan="15">Brak falowników</td></tr>';
    if (document.getElementById('batteriesTable')) document.getElementById('batteriesTable').innerHTML = batRows || '<tr><td colspan="12">Brak magazynu</td></tr>';

    if (document.getElementById('metersTable')) document.getElementById('metersTable').innerHTML = mtrRows || '<tr><td colspan="12">Brak licznika</td></tr>';
    if (document.getElementById('sumDc') && c) {
      document.getElementById('sumDc').innerText = Number(c.total_p_dc || 0).toFixed(0) + ' W';
      document.getElementById('sumAc').innerText = (c.total_p_ac || 0) + ' W';
      document.getElementById('meterAc').innerText = (c.meter_p_ac || 0) + ' W';
    }
    if (document.getElementById('sdInputP') && c) {
      document.getElementById('sdInputP').innerText = (c.sd_input_p || 0) + ' W'; document.getElementById('sdLoadP').innerText = (c.sd_load_p || 0) + ' W';
      document.getElementById('sdGridP').innerText = (c.sd_grid_p || 0) + ' W'; document.getElementById('sdBattP').innerText = (c.sd_batt_p || 0) + ' W';
      document.getElementById('sdActiveP').innerText = (c.sd_active_p || 0) + ' W';
    }

    const optTbl = document.getElementById('optimizersTable');
        const optInfo = document.getElementById('optPollInfo');
        if (optInfo) {
            if (data.opt_age_s >= 0 && data.opt_time) {
                const invTxt = (data.opt_inv_time && data.opt_inv_time !== '-') ? ` | Pomiar falownika: ${data.opt_inv_time}` : '';
                optInfo.innerText = `(Odczyt ESP32: ${data.opt_time} [${data.opt_age_s} s temu]${invTxt})`;
            } else {
                optInfo.innerText = '(Oczekiwanie na odczyt...)';
            }
        }
        if ( optTbl && data. optimizers) {
          let rows = '', uIn = 0, uOut = 0, iOut = 0, pwr = 0, en = 0;
          data.optimizers.forEach((x, n) => {
            uIn += +x.u_in || 0; uOut += +x.u_out || 0; iOut += +x.i_out || 0; pwr += +x.power || 0; en += +x.energy || 0;
              const sVal = (x.string_no && x.string_no < 65535) ? x.string_no : '-';
              const pVal = (x.position && x.position < 65535) ? x.position : '-';
        rows += `<tr><td>${n+1}</td><td>${x.addr}</td><td>${x.sn||'-'}</td><td>${sVal}</td><td>${pVal}</td><td>${x.status===1?'Online':'Offline'}</td><td>${f1(x.u_in)} V</td><td>${f1(x.u_out)} V</td><td>${f2(x.i_out)} A</td><td><b>${f1(x.power)} W</b></td><td>${f1(x.temp)} °C</td><td>${f2(x.energy)} kWh</td></tr>`;
      });
      optTbl.innerHTML = rows || '<tr><td colspan="12">Brak aktywnych optymalizatorów</td></tr>';
      const optDev = data.devices.find(d => d.active && d.type === 4);          const inv = data.devices.find(d => d.active && d.type === 1 && d.id === (optDev ? optDev.id : 2));
          const diff = (inv ? (+inv.p_dc1 || 0) : 0) - pwr;
          const diffU = (inv ? (+inv.u_pv1 || 0) : 0) - uOut;
          ['sUin','sUout','sIout','sPwr','sEn','diffUout','diffPwr'].forEach((id, k) => document.getElementById(id).innerText = data.optimizers.length ? [f1(uIn)+' V', f1(uOut)+' V', f2(iOut/data.optimizers.length)+' A', f1(pwr)+' W', f2(en)+' kWh', f1(diffU)+' V', f1(diff)+' W'][k] : '-');
        }
    
    // --- POCZĄTEK NOWEGO KODU DS18B20 ---
    const dsTbl = document.getElementById('ds18b20Table');
    if (dsTbl && data.ds18b20) {
        let dsRows = '';
        data.ds18b20.forEach((s, idx) => {
            const st = s.ok ? '<b style="color:green">OK</b>' : '<b style="color:red">ERR</b>';
            const tVal = (s.temp !== undefined && s.temp > -55) ? `${f1(s.temp)} °C` : '-';
            dsRows += `<tr><td>${idx + 1}</td><td>${s.address}</td><td><b>${s.name}</b></td><td>${f1(s.offset)} °C</td><td><strong>${tVal}</strong></td><td>${s.time}</td><td>${st}</td><td>${s.errors}</td></tr>`;
        });
        dsTbl.innerHTML = dsRows || '<tr><td colspan="8">Brak wykrytych czujników na GPIO 16</td></tr>';
    }

    if (!sensorsLoaded && data.ds18b20) {
        renderSensorsConfig(data.ds18b20);
        sensorsLoaded = true;
    }

    const stRes = await fetch('/api/status');
    if (stRes.ok) {
      const stData = await stRes.json();
      if (document.getElementById('statusJson')) document.getElementById('statusJson').innerText = JSON.stringify(stData, null, 2);
      if (document.getElementById('restartLog')) document.getElementById('restartLog').innerText = stData.restart_history;
      if (document.getElementById('sysTime')) document.getElementById('sysTime').innerText = stData.system_time || '-';
      if (document.getElementById('statusJson')) document.getElementById('statusJson').innerText = JSON.stringify(stData, null, 2);
    }
  } catch (e) { console.error('Blad odswiezania:', e); }
}



function renderDevicesConfig(devices) {
  const tbody = document.getElementById('devicesConfigTable');
  if (!tbody) return;

  let html = '';
  for (let i = 0; i < 7; i++) {
    const d = devices[i] || { active: false, type: 0, id: i + 1, name: 'Urządzenie ' + (i + 1), optCount: 0 };
    const isConnected = d.type !== 0;

    html += `<tr>
      <td><b>#${i + 1}</b></td>
      <td>
        <select id="devConn_${i}" onchange="toggleDevType(${i})">
          <option value="0" ${!isConnected ? 'selected' : ''}>Brak</option>
          <option value="1" ${isConnected ? 'selected' : ''}>Podłączony</option>
        </select>
      </td>
      <td>
        <select id="devType_${i}">
          <option value="0" ${d.type === 0 ? 'selected' : ''}>-- Brak --</option>
          <option value="1" ${d.type === 1 ? 'selected' : ''}>Huawei SUN2000 KTL Falownik</option>
          <option value="2" ${d.type === 2 ? 'selected' : ''}>3FDTSU666-H (via falownik)</option>
          <option value="3" ${d.type === 3 ? 'selected' : ''}>SDongle</option>
          <option value="4" ${d.type === 4 ? 'selected' : ''}>Optymalizator</option>
          <option value="5" ${d.type === 5 ? 'selected' : ''}>Magazyn Luna2000</option>
        </select>
      </td>
      <td><input type="number" id="devId_${i}" min="1" max="255" value="${d.id}" style="width:70px"></td>
      <td><input type="text" id="devName_${i}" value="${d.name}" style="width:160px"></td>
      <td><input type="number" id="devOpt_${i}" min="0" max="50" value="${d.optCount || 0}" style="width:70px"></td>
      <td>
        <select id="devAct_${i}">
          <option value="true" ${d.active ? 'selected' : ''}>ON (Aktywny)</option>
          <option value="false" ${!d.active ? 'selected' : ''}>OFF (Wyłączony)</option>
        </select>
      </td>
    </tr>`;
  }
  tbody.innerHTML = html;
}

function toggleDevType(idx) {
  const conn = document.getElementById('devConn_' + idx).value;
  const typeSel = document.getElementById('devType_' + idx);
  if (conn === '0') {
    typeSel.value = '0';
    document.getElementById('devAct_' + idx).value = 'false';
  } else if (typeSel.value === '0') {
    typeSel.value = '1';
  }
}

async function scanWifi() {
  const list = document.getElementById('wifiList');
  list.innerHTML = '<tr><td colspan="5">Skanowanie sieci WiFi...</td></tr>';
  const res = await fetch('/api/wifi_scan');
  const nets = await res.json();
  let html = '';
  nets.forEach(n => {
    html += `<tr><td>${n.ssid}</td><td>${n.channel}</td><td>${n.rssi} dBm</td><td>${n.enc}</td><td><button onclick="document.getElementById('netSsid').value='${n.ssid}'">Wybierz</button></td></tr>`;
  });
  list.innerHTML = html;
}

async function sendJson(payload) {
  const res = await fetch('/api/save', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(payload)
  });
  alert(await res.text());
}

function saveAuth() {
  sendJson({
    oldPass: document.getElementById('oldPass').value,
    newUser: document.getElementById('newUser').value,
    newPass: document.getElementById('newPass').value
  });
}

async function saveWatchdog() {
  await sendJson({
    wdtEnabled: document.getElementById('wdtEnabled').value === 'true'
  });
  devicesLoaded = false;
  refreshData();
}

function saveNetwork() {
  sendJson({
    apMode: document.getElementById('netApMode').value === 'true',
    useDHCP: document.getElementById('netDhcp').value === 'true',
    mdnsName: document.getElementById('netMdns').value,
    webPort: parseInt(document.getElementById('netPort').value),
    ssid: document.getElementById('netSsid').value,
    password: document.getElementById('netPass').value,
    ip: document.getElementById('netIp').value,
    sn: document.getElementById('netSn').value,
    gw: document.getElementById('netGw').value,
    dns1: document.getElementById('netDns1').value
  });
}

async function saveBridgeFull() {
  const devicesList = [];
  for (let i = 0; i < 7; i++) {
    devicesList.push({
      active: document.getElementById('devAct_' + i).value === 'true',
      type: parseInt(document.getElementById('devType_' + i).value),
      id: parseInt(document.getElementById('devId_' + i).value),
      name: document.getElementById('devName_' + i).value,
      optCount: parseInt(document.getElementById('devOpt_' + i).value)
    });
  }

  const payload = {
    sdongleIP: document.getElementById('sdIp').value,
    sdonglePort: parseInt(document.getElementById('sdPort').value),
    sdongleID: parseInt(document.getElementById('sdId').value),
    sdongleActive: document.getElementById('sdActive').value === 'true',
    slavePort: parseInt(document.getElementById('slPort').value),
    slaveMaxClients: parseInt(document.getElementById('slClients').value),
    slaveActive: document.getElementById('slActive').value === 'true',
    devices: devicesList
  };

  await sendJson(payload);
  devicesLoaded = false;
  refreshData();
}

async function postAction(url, msg) {
  if (!confirm(msg)) return;
  const res = await fetch(url, { method: 'POST' });
  alert(await res.text());
  refreshData();
}

window.addEventListener('DOMContentLoaded', () => {
  if (new URLSearchParams(window.location.search).get('kiosk') === '1') {
    document.querySelector('.sidebar').style.display = 'none';
    document.getElementById('exitKiosk').style.display = 'inline';
  }
  refreshData();
  setInterval(refreshData, 5000);
});

function renderSensorsConfig(sensors) {
    const tbody = document.getElementById('dsConfigTable');
    if (!tbody) return;
    if (!sensors || sensors.length === 0) {
        tbody.innerHTML = '<tr><td colspan="6">Brak podłączonych czujników DS18B20 na GPIO 16</td></tr>';
        return;
    }
    let html = '';
    sensors.forEach((s, idx) => {
        const st = s.ok ? '<b style="color:green">OK</b>' : '<b style="color:red">ERR</b>';
        const tVal = (s.temp !== undefined && s.temp > -55) ? `${Number(s.temp).toFixed(1)} °C` : '-';
        html += `<tr>
            <td><b>#${idx + 1}</b></td>
            <td><input type="text" id="dsAddr_${idx}" value="${s.address}" readonly style="background:#eee; width:165px; text-align:center;"></td>
            <td><input type="text" id="dsName_${idx}" value="${s.name}" style="width:180px;"></td>
            <td><input type="number" step="0.1" id="dsOff_${idx}" value="${Number(s.offset).toFixed(1)}" style="width:80px;"></td>
            <td><b>${tVal}</b></td>
            <td>${st}</td>
        </tr>`;
    });
    tbody.innerHTML = html;
}

async function saveSensors() {
    const list = [];
    for (let i = 0; i < 8; i++) {
        const addrEl = document.getElementById('dsAddr_' + i);
        if (!addrEl) break;
        list.push({
            address: addrEl.value,
            name: document.getElementById('dsName_' + i).value,
            offset: parseFloat(document.getElementById('dsOff_' + i).value) || 0.0
        });
    }
    await sendJson({ ds18b20: list });
    sensorsLoaded = false;
    refreshData();
}
