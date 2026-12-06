let devicesLoaded = false;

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
      renderDevicesConfig(data.devices);
      devicesLoaded = true;
    }

    let htmlRows = '';
    for (const dev of data.devices) {
      if (dev.type === 0 && !dev.active) continue;

      const lastSeen = dev.last_age < 0 ? 'Brak' : `${dev.last_age} s temu`;
      let statusBadge = '<b style="color:red">WAIT</b>';
      if (!dev.active) statusBadge = '<b style="color:gray">OFF</b>';
      else if (dev.last_age >= 0 && dev.last_age < 30) statusBadge = '<b style="color:green">OK</b>';

      const isInv = (dev.type === 1);
      const modelTxt = dev.model || (dev.type === 3 ? 'SDongle' : '-');
      const f1 = v => (isInv && v !== undefined) ? v.toFixed(1) : '-';
      const f2 = v => (isInv && v !== undefined) ? v.toFixed(2) : '-';
      const raw = v => (isInv && v !== undefined) ? v : '-';

      htmlRows += `<tr>
        <td>${dev.index}</td><td>${dev.id}</td><td><b>${dev.name}</b></td><td>${modelTxt}</td>
        <td>${lastSeen}</td><td>${statusBadge}</td><td>${dev.errors}</td>
        <td>${raw(dev.p_dc)}</td><td>${raw(dev.p_ac)}</td>
        <td>${isInv && dev.u_dc !== undefined ? dev.u_dc.toFixed(1) + ' V' : '-'}</td>
        <td>${isInv && dev.i_dc !== undefined ? dev.i_dc.toFixed(2) + ' A' : '-'}</td>
        <td>${f2(dev.en_gen)}</td><td>${f2(dev.en_day)}</td>
        <td>${f1(dev.v_l1)}</td><td>${f1(dev.v_l2)}</td><td>${f1(dev.v_l3)}</td>
        <td>${f2(dev.i_l1)}</td><td>${f2(dev.i_l2)}</td><td>${f2(dev.i_l3)}</td>
        <td>${isInv && dev.temp !== undefined ? dev.temp.toFixed(1) + ' °C' : '-'}</td>
        <td>${isInv && dev.pf !== undefined ? dev.pf.toFixed(3) : '-'}</td>
        <td>${isInv && dev.status_fw !== undefined ? '0x' + dev.status_fw.toString(16).toUpperCase() : '-'}</td>
      </tr>`;
    }

    const tbl = document.getElementById('invertersTable');
    if (tbl) tbl.innerHTML = htmlRows || '<tr><td colspan="22">Brak aktywnych urządzeń</td></tr>';

    if (document.getElementById('sumDc') && c) {
      document.getElementById('sumDc').innerText = Number(c.total_p_dc || 0).toFixed(0) + ' W';
      document.getElementById('sumAc').innerText = (c.total_p_ac || 0) + ' W';
      document.getElementById('meterAc').innerText = (c.meter_p_ac || 0) + ' W';
    }

    if (document.getElementById('sdInputP') && c) {
      document.getElementById('sdInputP').innerText = (c.sd_input_p || 0) + ' W';
      document.getElementById('sdLoadP').innerText = (c.sd_load_p || 0) + ' W';
      document.getElementById('sdGridP').innerText = (c.sd_grid_p || 0) + ' W';
      document.getElementById('sdBattP').innerText = (c.sd_batt_p || 0) + ' W';
      document.getElementById('sdActiveP').innerText = (c.sd_active_p || 0) + ' W';
    }

    const stRes = await fetch('/api/status');
    if (stRes.ok) {
      const stData = await stRes.json();
      if (document.getElementById('statusJson')) {
        document.getElementById('statusJson').innerText = JSON.stringify(stData, null, 2);
      }
      if (document.getElementById('restartLog')) {
        document.getElementById('restartLog').innerText = stData.restart_history;
      }
    }
  } catch (e) {
    console.error('Blad odswiezania:', e);
  }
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
  refreshData();
  setInterval(refreshData, 5000);
});
