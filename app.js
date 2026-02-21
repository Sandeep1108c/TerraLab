/* ═══════════════════════════════════════════════════════════
   TerraLab — Dashboard Logic
   Fetches sensor data from ESP32, updates UI & Chart.js graphs
   ═══════════════════════════════════════════════════════════ */

// ┌──────────────────────────────────────────────┐
// │  CONFIGURATION                               │
// └──────────────────────────────────────────────┘
const DATA_URL = "/data";                  // Relative path — works when served from ESP32
const POLL_MS = 3000;                     // Fetch interval
const MAX_POINTS = 20;                       // Rolling window size

// ┌──────────────────────────────────────────────┐
// │  HISTORICAL DATA ARRAYS                      │
// └──────────────────────────────────────────────┘
const history = {
  labels: [],   // time labels (HH:MM:SS)
  temp: [],
  soil1: [],
  soil2: [],
  mq135: [],
  mq7: [],
};

// ┌──────────────────────────────────────────────┐
// │  DOM REFERENCES                              │
// └──────────────────────────────────────────────┘
const dom = {
  temp: document.getElementById("valTemp"),
  ph: document.getElementById("valPH"),
  tds: document.getElementById("valTDS"),
  turbidity: document.getElementById("valTurbidity"),
  soil1: document.getElementById("valSoil1"),
  soil2: document.getElementById("valSoil2"),
  mq135: document.getElementById("valMQ135"),
  mq7: document.getElementById("valMQ7"),
  status: document.getElementById("connectionStatus"),
  dot: document.querySelector(".pulse-dot"),
};

// ┌──────────────────────────────────────────────┐
// │  CHART.JS SETUP                              │
// └──────────────────────────────────────────────┘

// Shared defaults for all charts
Chart.defaults.font.family = "'Outfit', sans-serif";
Chart.defaults.font.size = 12;
Chart.defaults.color = "#94a3b8";
Chart.defaults.plugins.legend.labels.usePointStyle = true;
Chart.defaults.plugins.legend.labels.pointStyleWidth = 10;

/**
 * Build a gradient fill for a dataset line.
 */
function gradient(ctx, color, alpha1 = 0.35, alpha2 = 0.0) {
  const g = ctx.createLinearGradient(0, 0, 0, ctx.canvas.height);
  g.addColorStop(0, color.replace("1)", `${alpha1})`));
  g.addColorStop(1, color.replace("1)", `${alpha2})`));
  return g;
}

/** Shared axis/grid options */
function scaleOpts() {
  return {
    x: {
      grid: { color: "rgba(80,180,120,0.08)", drawBorder: false },
      ticks: { maxRotation: 0, autoSkipPadding: 12 },
    },
    y: {
      grid: { color: "rgba(80,180,120,0.08)", drawBorder: false },
      beginAtZero: false,
      ticks: { padding: 6 },
    },
  };
}

// ────────── Water Temperature Chart ──────────
const ctxWater = document.getElementById("chartWater").getContext("2d");
const chartWater = new Chart(ctxWater, {
  type: "line",
  data: {
    labels: history.labels,
    datasets: [{
      label: "Temp (°C)",
      data: history.temp,
      borderColor: "#38bdf8",
      backgroundColor: gradient(ctxWater, "rgba(56,189,248,1)"),
      borderWidth: 2.5,
      pointRadius: 3,
      pointBackgroundColor: "#38bdf8",
      pointBorderColor: "#0b1a12",
      pointBorderWidth: 1.5,
      tension: 0.35,
      fill: true,
    }],
  },
  options: {
    responsive: true,
    maintainAspectRatio: false,
    interaction: { mode: "index", intersect: false },
    plugins: { legend: { display: true, position: "top" } },
    scales: scaleOpts(),
    animation: { duration: 400, easing: "easeInOutQuart" },
  },
});

// ────────── Soil Moisture Chart ──────────
const ctxSoil = document.getElementById("chartSoil").getContext("2d");
const chartSoil = new Chart(ctxSoil, {
  type: "line",
  data: {
    labels: history.labels,
    datasets: [
      {
        label: "Soil 1 (%)",
        data: history.soil1,
        borderColor: "#a3e635",
        backgroundColor: gradient(ctxSoil, "rgba(163,230,53,1)", 0.25),
        borderWidth: 2.5,
        pointRadius: 3,
        pointBackgroundColor: "#a3e635",
        pointBorderColor: "#0b1a12",
        pointBorderWidth: 1.5,
        tension: 0.35,
        fill: true,
      },
      {
        label: "Soil 2 (%)",
        data: history.soil2,
        borderColor: "#22d3ee",
        backgroundColor: gradient(ctxSoil, "rgba(34,211,238,1)", 0.15),
        borderWidth: 2.5,
        pointRadius: 3,
        pointBackgroundColor: "#22d3ee",
        pointBorderColor: "#0b1a12",
        pointBorderWidth: 1.5,
        tension: 0.35,
        fill: true,
      },
    ],
  },
  options: {
    responsive: true,
    maintainAspectRatio: false,
    interaction: { mode: "index", intersect: false },
    plugins: { legend: { display: true, position: "top" } },
    scales: scaleOpts(),
    animation: { duration: 400, easing: "easeInOutQuart" },
  },
});

// ────────── Air Quality Chart ──────────
const ctxAir = document.getElementById("chartAir").getContext("2d");
const chartAir = new Chart(ctxAir, {
  type: "line",
  data: {
    labels: history.labels,
    datasets: [
      {
        label: "MQ-135",
        data: history.mq135,
        borderColor: "#c084fc",
        backgroundColor: gradient(ctxAir, "rgba(192,132,252,1)", 0.25),
        borderWidth: 2.5,
        pointRadius: 3,
        pointBackgroundColor: "#c084fc",
        pointBorderColor: "#0b1a12",
        pointBorderWidth: 1.5,
        tension: 0.35,
        fill: true,
      },
      {
        label: "MQ-7",
        data: history.mq7,
        borderColor: "#fb923c",
        backgroundColor: gradient(ctxAir, "rgba(251,146,60,1)", 0.15),
        borderWidth: 2.5,
        pointRadius: 3,
        pointBackgroundColor: "#fb923c",
        pointBorderColor: "#0b1a12",
        pointBorderWidth: 1.5,
        tension: 0.35,
        fill: true,
      },
    ],
  },
  options: {
    responsive: true,
    maintainAspectRatio: false,
    interaction: { mode: "index", intersect: false },
    plugins: { legend: { display: true, position: "top" } },
    scales: scaleOpts(),
    animation: { duration: 400, easing: "easeInOutQuart" },
  },
});

// ┌──────────────────────────────────────────────┐
// │  HELPER FUNCTIONS                            │
// └──────────────────────────────────────────────┘

/**
 * Convert raw analog soil value (0–4095 for ESP32 12-bit ADC) to percentage.
 * Higher analog value = drier soil, so we invert.
 */
function soilToPercent(raw) {
  const clamped = Math.max(0, Math.min(4095, raw));
  return ((4095 - clamped) / 4095 * 100).toFixed(1);
}

/**
 * Push a value into an array, keeping at most MAX_POINTS entries.
 */
function pushCapped(arr, value) {
  arr.push(value);
  if (arr.length > MAX_POINTS) arr.shift();
}

/**
 * Flash-animate a metric value when it changes.
 */
function flashEl(el) {
  el.classList.remove("flash");
  void el.offsetWidth; // force reflow
  el.classList.add("flash");
}

/**
 * Get a readable time label (HH:MM:SS).
 */
function timeLabel() {
  const d = new Date();
  return d.toLocaleTimeString("en-GB", { hour12: false });
}

// ┌──────────────────────────────────────────────┐
// │  DATA FETCH & UI UPDATE                      │
// └──────────────────────────────────────────────┘
async function fetchData() {
  try {
    const res = await fetch(DATA_URL);
    const data = await res.json();

    // ── Update live readings ──
    setMetric(dom.temp, data.temp.toFixed(1));
    setMetric(dom.ph, data.ph);
    setMetric(dom.tds, data.tds);
    setMetric(dom.turbidity, data.turbidity);

    const s1 = soilToPercent(data.soil1);
    const s2 = soilToPercent(data.soil2);
    setMetric(dom.soil1, s1);
    setMetric(dom.soil2, s2);

    setMetric(dom.mq135, data.mq135);
    setMetric(dom.mq7, data.mq7);

    // ── Update history arrays ──
    pushCapped(history.labels, timeLabel());
    pushCapped(history.temp, data.temp);
    pushCapped(history.soil1, parseFloat(s1));
    pushCapped(history.soil2, parseFloat(s2));
    pushCapped(history.mq135, data.mq135);
    pushCapped(history.mq7, data.mq7);

    // ── Update charts ──
    chartWater.update();
    chartSoil.update();
    chartAir.update();

    // ── Connection status ──
    setOnline(true);

  } catch (err) {
    console.warn("Fetch error:", err);
    setOnline(false);
  }
}

/**
 * Update a metric element's text and trigger a flash animation.
 */
function setMetric(el, value) {
  if (el.textContent !== String(value)) {
    el.textContent = value;
    flashEl(el);
  }
}

/**
 * Toggle the connection indicator.
 */
function setOnline(online) {
  if (online) {
    dom.status.textContent = "Live";
    dom.dot.classList.add("live");
  } else {
    dom.status.textContent = "Reconnecting…";
    dom.dot.classList.remove("live");
  }
}

// ┌──────────────────────────────────────────────┐
// │  BOOTSTRAP                                   │
// └──────────────────────────────────────────────┘
fetchData();                           // First fetch immediately
setInterval(fetchData, POLL_MS);       // Then every 3 seconds
