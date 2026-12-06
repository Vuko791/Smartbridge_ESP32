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

    let rows = '';
    data.devices.forEach(d => {
      // Na stronie głównej pokazujemy tylko aktywne urządzenia (lub te o typie innym niż Brak)
      if (d.type === 0 && !d.active) return;

      let pDc = '-', pAc = '-', uDc = '-', iDc = '-';
      if (d.id === 1 && d.type === 1) {
        pDc = c.id1_p_dc.toFixed(0);
        pAc = c.id1_p_ac;
        uDc = c.id1_u_dc.toFixed(1);
        iDc = c.id1_i_dc.toFixed(2);
      }
      if (d.id === 2 && d.type === 1) {
        pDc = c.id2_p_dc.toFixed(0);
        pAc = c.id2_p_ac;
        uDc = c.id2_u_dc.toFixed(1);
        iDc = c.id2_i_dc.toFixed(2);
      }

      let ageTxt = d.last_age < 0 ? 'Brak' : d.last_age + ' s temu';
      let stTxt = '';
      if (!d.active) {
        stTxt = '<b style="color:gray">OFF</b>';
      } else if (d.last_age >= 0 && d.last_age < 30) {
        stTxt = '<b style="color:green">OK</b>';
      } else {
        stTxt = '<b style="color:red">WAIT</b>';
      }

      rows += `<tr>
        <td>${d.index}</td>
        <td>${d.id}</td>
        <td>${d.name}</td>
        <td>Modbus TCP</td>
        <td>${ageTxt}</td>
        <td>${stTxt}</td>
        <td>${d.errors}</td>
        <td>${pDc}</td>
        <td>${pAc}</td>
        <td>${uDc}</td>
        <td>${iDc}</td>
      </tr>`;
    });

    if (document.getElementById('invertersTable')) {
      document.getElementById('invertersTable').innerHTML = rows || '<tr><td colspan="11">Brak aktywnych urządzeń</td></tr>';
    }

    if (document.getElementById('sdInputP')) {
      document.getElementById('sdInputP').innerText = c.sd_input_p + ' W';
      document.getElementById('sdLoadP').innerText = c.sd_load_p + ' W';
      document.getElementById('sdGridP').innerText = c.sd_grid_p + ' W';
      document.getElementById('sdBattP').innerText = c.sd_batt_p + ' W';
      document.getElementById('sdActiveP').innerText = c.sd_active_p + ' W';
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
