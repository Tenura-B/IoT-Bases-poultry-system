// Firebase Configuration (extracted from Arduino code)
const firebaseConfig = {
    databaseURL: "https://smart-egg-farm-system-default-rtdb.asia-southeast1.firebasedatabase.app",
    authToken: "4i67jbcpVnb7QJYaaPXHGQUvZiI0wNRPrZsjtEgU"
};

// Firebase REST API Configuration (matching Arduino approach)
const FIREBASE_DB_URL = "https://smart-egg-farm-system-default-rtdb.asia-southeast1.firebasedatabase.app";
const FIREBASE_DB_AUTH = "4i67jbcpVnb7QJYaaPXHGQUvZiI0wNRPrZsjtEgU";

// Firebase REST API helper functions (matching Arduino code)
function firebasePath(path) {
    let url = FIREBASE_DB_URL + path + ".json";
    if (FIREBASE_DB_AUTH.length > 0) url += "?auth=" + FIREBASE_DB_AUTH;
    return url;
}

async function firebaseGet(path) {
    try {
        const response = await fetch(firebasePath(path));
        if (response.ok) {
            return await response.json();
        }
        throw new Error(`HTTP ${response.status}`);
    } catch (error) {
        console.error('Firebase GET error:', error);
        return null;
    }
}

async function firebasePut(path, data) {
    try {
        const response = await fetch(firebasePath(path), {
            method: 'PUT',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify(data)
        });
        return response.ok;
    } catch (error) {
        console.error('Firebase PUT error:', error);
        return false;
    }
}

// Global variables
let gauges = {};
let isConnected = false;
let lastUpdateTime = null;

// Gauge configurations (matching Arduino thresholds)
const gaugeConfigs = {
    temp: {
        min: 0,
        max: 50,
        unit: '°C',
        thresholds: { warning: 27, danger: 28 }, // TEMP_OFF_C and TEMP_ON_C from Arduino
        colors: { normal: '#51cf66', warning: '#ffd43b', danger: '#ff6b6b' }
    },
    humidity: {
        min: 0,
        max: 100,
        unit: '%',
        thresholds: { warning: 67, danger: 70 }, // HUM_OFF_PCT and HUM_ON_PCT from Arduino
        colors: { normal: '#51cf66', warning: '#ffd43b', danger: '#ff6b6b' }
    },
    nh3: {
        min: 0,
        max: 50,
        unit: 'ppm',
        thresholds: { warning: 20, danger: 25 }, // NH3_OFF_PPM and NH3_ON_PPM from Arduino
        colors: { normal: '#51cf66', warning: '#ffd43b', danger: '#ff6b6b' }
    },
    feed: {
        min: 0,
        max: 1000,
        unit: 'g',
        thresholds: { warning: 300, danger: 200 }, // FEED_EMPTY_THRESH_G from Arduino
        colors: { normal: '#51cf66', warning: '#ffd43b', danger: '#ff6b6b' }
    }
};

// Initialize gauges
function initializeGauges() {
    const gaugeElements = ['tempGauge', 'humidityGauge', 'nh3Gauge', 'feedGauge'];
    
    gaugeElements.forEach((elementId, index) => {
        const canvas = document.getElementById(elementId);
        const ctx = canvas.getContext('2d');
        const configKey = Object.keys(gaugeConfigs)[index];
        const config = gaugeConfigs[configKey];
        
        // Set canvas size
        canvas.width = 200;
        canvas.height = 200;
        
        gauges[configKey] = {
            canvas: canvas,
            ctx: ctx,
            config: config,
            currentValue: 0
        };
        
        drawGauge(configKey, 0);
    });
}

// Draw gauge
function drawGauge(type, value) {
    const gauge = gauges[type];
    const { ctx, config } = gauge;
    const canvas = gauge.canvas;
    
    // Clear canvas
    ctx.clearRect(0, 0, canvas.width, canvas.height);
    
    const centerX = canvas.width / 2;
    const centerY = canvas.height / 2;
    const radius = 80;
    
    // Draw background arc
    ctx.beginPath();
    ctx.arc(centerX, centerY, radius, Math.PI, 2 * Math.PI);
    ctx.lineWidth = 20;
    ctx.strokeStyle = '#e9ecef';
    ctx.stroke();
    
    // Calculate angle for value
    const normalizedValue = (value - config.min) / (config.max - config.min);
    const angle = Math.PI + (normalizedValue * Math.PI);
    
    // Determine color based on thresholds
    let color = config.colors.normal;
    if (value >= config.thresholds.danger) {
        color = config.colors.danger;
    } else if (value >= config.thresholds.warning) {
        color = config.colors.warning;
    }
    
    // Draw value arc
    ctx.beginPath();
    ctx.arc(centerX, centerY, radius, Math.PI, angle);
    ctx.lineWidth = 20;
    ctx.strokeStyle = color;
    ctx.lineCap = 'round';
    ctx.stroke();
    
    // Draw center circle
    ctx.beginPath();
    ctx.arc(centerX, centerY, 15, 0, 2 * Math.PI);
    ctx.fillStyle = color;
    ctx.fill();
    
    // Draw value text
    ctx.fillStyle = '#333';
    ctx.font = 'bold 24px Arial';
    ctx.textAlign = 'center';
    ctx.fillText(value.toFixed(1), centerX, centerY + 8);
    
    // Draw unit
    ctx.font = '14px Arial';
    ctx.fillStyle = '#666';
    ctx.fillText(config.unit, centerX, centerY + 30);
    
    gauge.currentValue = value;
}

// Update gauge status
function updateGaugeStatus(type, value) {
    const config = gaugeConfigs[type];
    const statusElement = document.getElementById(type + 'Status');
    
    let status = 'normal';
    if (value >= config.thresholds.danger) {
        status = 'danger';
    } else if (value >= config.thresholds.warning) {
        status = 'warning';
    }
    
    statusElement.className = `gauge-status ${status}`;
    
    const statusTexts = {
        temp: { normal: 'Normal', warning: 'Warm', danger: 'Hot' },
        humidity: { normal: 'Normal', warning: 'Humid', danger: 'Very Humid' },
        nh3: { normal: 'Normal', warning: 'High', danger: 'Dangerous' },
        feed: { normal: 'Full', warning: 'Low', danger: 'Empty' }
    };
    
    statusElement.textContent = statusTexts[type][status];
}

// Update sensor values
function updateSensorValues(data) {
    // Update gauges
    if (data.temperature_c !== undefined) {
        drawGauge('temp', data.temperature_c);
        updateGaugeStatus('temp', data.temperature_c);
        document.getElementById('tempValue').textContent = data.temperature_c.toFixed(1) + '°C';
    }
    
    if (data.humidity_pct !== undefined) {
        drawGauge('humidity', data.humidity_pct);
        updateGaugeStatus('humidity', data.humidity_pct);
        document.getElementById('humidityValue').textContent = data.humidity_pct.toFixed(1) + '%';
    }
    
    if (data.nh3_ppm !== undefined) {
        drawGauge('nh3', data.nh3_ppm);
        updateGaugeStatus('nh3', data.nh3_ppm);
        document.getElementById('nh3Value').textContent = data.nh3_ppm.toFixed(1) + 'ppm';
    }
    
    if (data.feed_weight_g !== undefined) {
        drawGauge('feed', data.feed_weight_g);
        updateGaugeStatus('feed', data.feed_weight_g);
        document.getElementById('feedValue').textContent = data.feed_weight_g.toFixed(1) + 'g';
    }
    
    // Update status indicators
    if (data.water_level !== undefined) {
        const waterStatus = document.getElementById('waterStatus');
        waterStatus.textContent = data.water_level ? 'Present' : 'Low';
        waterStatus.className = `status-value ${data.water_level ? 'normal' : 'warning'}`;
    }
    
    if (data.ldr_raw !== undefined) {
        const lightLevel = document.getElementById('lightLevel');
        lightLevel.textContent = data.ldr_raw ? 'Dark' : 'Bright';
        lightLevel.className = `status-value ${data.ldr_raw ? 'normal' : 'info'}`;
    }
    
    // Update last update time
    lastUpdateTime = new Date();
    document.getElementById('lastUpdate').textContent = lastUpdateTime.toLocaleTimeString();
}

// Update control states
function updateControlStates(data) {
    const controls = ['fanTH', 'fanNH3', 'pump', 'light'];
    
    controls.forEach(control => {
        const toggle = document.getElementById(control + 'Toggle');
        const status = document.getElementById(control + 'Status');
        
        if (data[control] !== undefined) {
            toggle.checked = data[control];
            status.textContent = data[control] ? 'ON' : 'OFF';
            status.className = `control-status ${data[control] ? 'on' : 'off'}`;
        }
    });
}

// Send control command to Firebase (matching Arduino structure)
async function sendControlCommand(control, mode, state) {
    try {
        const controlData = {
            mode: mode,
            state: state
        };
        
        const success = await firebasePut(`/controls/${control}`, controlData);
        if (success) {
            console.log(`Control ${control} updated successfully`);
            showNotification(`${control} updated to ${mode} mode`, 'info');
        } else {
            throw new Error('PUT request failed');
        }
    } catch (error) {
        console.error('Error updating control:', error);
        showNotification('Failed to update control', 'error');
    }
}

// Show notification
function showNotification(message, type = 'info') {
    // Create notification element
    const notification = document.createElement('div');
    notification.className = `notification ${type}`;
    notification.innerHTML = `
        <i class="fas fa-${type === 'error' ? 'exclamation-circle' : 'info-circle'}"></i>
        <span>${message}</span>
    `;
    
    // Add to page
    document.body.appendChild(notification);
    
    // Show notification
    setTimeout(() => notification.classList.add('show'), 100);
    
    // Remove after 3 seconds
    setTimeout(() => {
        notification.classList.remove('show');
        setTimeout(() => notification.remove(), 300);
    }, 3000);
}

// Add notification styles
const notificationStyles = `
    .notification {
        position: fixed;
        top: 20px;
        right: 20px;
        background: white;
        padding: 15px 20px;
        border-radius: 10px;
        box-shadow: 0 4px 12px rgba(0, 0, 0, 0.15);
        display: flex;
        align-items: center;
        gap: 10px;
        transform: translateX(100%);
        transition: transform 0.3s ease;
        z-index: 1001;
        border-left: 4px solid;
    }
    
    .notification.show {
        transform: translateX(0);
    }
    
    .notification.info {
        border-left-color: #74c0fc;
    }
    
    .notification.error {
        border-left-color: #ff6b6b;
    }
    
    .notification i {
        color: #333;
    }
`;

// Add styles to head
const styleSheet = document.createElement('style');
styleSheet.textContent = notificationStyles;
document.head.appendChild(styleSheet);

// Setup event listeners
function setupEventListeners() {
    // Control mode changes
    const modeSelects = ['fanTHMode', 'fanNH3Mode', 'pumpMode', 'lightMode'];
    modeSelects.forEach(selectId => {
        const select = document.getElementById(selectId);
        const control = selectId.replace('Mode', '');
        
        select.addEventListener('change', (e) => {
            const toggle = document.getElementById(control + 'Toggle');
            sendControlCommand(control, e.target.value, toggle.checked);
        });
    });
    
    // Control toggles
    const toggles = ['fanTHToggle', 'fanNH3Toggle', 'pumpToggle', 'lightToggle'];
    toggles.forEach(toggleId => {
        const toggle = document.getElementById(toggleId);
        const control = toggleId.replace('Toggle', '');
        
        toggle.addEventListener('change', (e) => {
            const modeSelect = document.getElementById(control + 'Mode');
            sendControlCommand(control, modeSelect.value, e.target.checked);
        });
    });
}

// Fetch latest sensor data (matching Arduino data structure)
async function fetchLatestSensorData() {
    try {
        const historyData = await firebaseGet('/history');
        if (historyData) {
            // Get the latest date
            const dates = Object.keys(historyData).sort();
            if (dates.length > 0) {
                const latestDate = dates[dates.length - 1];
                const timeData = historyData[latestDate];
                
                // Get the latest time entry
                const times = Object.keys(timeData).sort();
                if (times.length > 0) {
                    const latestTime = times[times.length - 1];
                    const latestData = timeData[latestTime];
                    
                    updateSensorValues(latestData);
                    updateControlStates(latestData);
                    
                    // Hide loading overlay
                    document.getElementById('loadingOverlay').classList.add('hidden');
                    
                    // Update connection status
                    if (!isConnected) {
                        isConnected = true;
                        updateConnectionStatus(true);
                    }
                    
                    return true;
                }
            }
        }
        return false;
    } catch (error) {
        console.error('Error fetching sensor data:', error);
        return false;
    }
}

// Fetch control states
async function fetchControlStates() {
    try {
        const controls = await firebaseGet('/controls');
        if (controls) {
            updateControlStates(controls);
            return true;
        }
        return false;
    } catch (error) {
        console.error('Error fetching control states:', error);
        return false;
    }
}

// Fetch recent alerts
async function fetchRecentAlerts() {
    try {
        const alerts = await firebaseGet('/alerts');
        if (alerts) {
            const alertKeys = Object.keys(alerts).sort();
            const recentAlerts = alertKeys.slice(-5).map(key => alerts[key]);
            recentAlerts.forEach(alert => addAlert(alert));
            return true;
        }
        return false;
    } catch (error) {
        console.error('Error fetching alerts:', error);
        return false;
    }
}

// Setup data polling (matching Arduino's 5-second interval)
function setupFirebaseListeners() {
    // Initial data fetch
    fetchLatestSensorData();
    fetchControlStates();
    fetchRecentAlerts();
    
    // Poll for updates every 5 seconds (matching Arduino's SENSOR_PUSH_MS)
    setInterval(async () => {
        const sensorSuccess = await fetchLatestSensorData();
        const controlSuccess = await fetchControlStates();
        
        if (!sensorSuccess && !controlSuccess) {
            updateConnectionStatus(false);
        }
    }, 5000);
    
    // Poll for alerts every 10 seconds
    setInterval(fetchRecentAlerts, 10000);
}

// Update connection status
function updateConnectionStatus(connected) {
    const statusDot = document.getElementById('connectionStatus');
    const statusText = document.getElementById('connectionText');
    
    if (connected) {
        statusDot.className = 'status-dot connected';
        statusText.textContent = 'Connected';
        isConnected = true;
    } else {
        statusDot.className = 'status-dot connecting';
        statusText.textContent = 'Disconnected';
        isConnected = false;
    }
}

// Add alert to alerts container
function addAlert(alert) {
    const alertsContainer = document.getElementById('alertsContainer');
    
    // Remove "no alerts" message if present
    const noAlerts = alertsContainer.querySelector('.no-alerts');
    if (noAlerts) {
        noAlerts.remove();
    }
    
    // Create alert element
    const alertElement = document.createElement('div');
    alertElement.className = `alert-item ${alert.level || 'info'}`;
    
    const iconClass = {
        warning: 'fas fa-exclamation-triangle',
        danger: 'fas fa-exclamation-circle',
        info: 'fas fa-info-circle'
    }[alert.level] || 'fas fa-info-circle';
    
    const time = new Date(alert.timestamp * 1000).toLocaleString();
    
    alertElement.innerHTML = `
        <div class="alert-icon">
            <i class="${iconClass}"></i>
        </div>
        <div class="alert-content">
            <div class="alert-message">${alert.message}</div>
            <div class="alert-time">${time}</div>
        </div>
    `;
    
    // Add to top of alerts
    alertsContainer.insertBefore(alertElement, alertsContainer.firstChild);
    
    // Limit to 5 alerts
    const alerts = alertsContainer.querySelectorAll('.alert-item');
    if (alerts.length > 5) {
        alerts[alerts.length - 1].remove();
    }
}

// Initialize dashboard
function initializeDashboard() {
    initializeGauges();
    setupEventListeners();
    setupFirebaseListeners();
    
    // Show initial loading state
    updateConnectionStatus(false);
    
    // Simulate initial data if Firebase is not available
    setTimeout(() => {
        if (!isConnected) {
            console.log('Firebase not available, using demo data');
            updateSensorValues({
                temperature_c: 25.5,
                humidity_pct: 65.2,
                nh3_ppm: 15.8,
                feed_weight_g: 450.0,
                water_level: true,
                ldr_raw: 0,
                fanTH: false,
                fanNH3: false,
                pump: false,
                light: true
            });
            updateControlStates({
                fanTH: false,
                fanNH3: false,
                pump: false,
                light: true
            });
            document.getElementById('loadingOverlay').classList.add('hidden');
            updateConnectionStatus(true);
        }
    }, 3000);
}

// Start dashboard when page loads
document.addEventListener('DOMContentLoaded', initializeDashboard);

// Handle page visibility changes
document.addEventListener('visibilitychange', () => {
    if (document.hidden) {
        // Page is hidden, pause updates
        console.log('Dashboard paused');
    } else {
        // Page is visible, resume updates
        console.log('Dashboard resumed');
    }
});

// Handle window resize
window.addEventListener('resize', () => {
    // Redraw gauges on resize
    Object.keys(gauges).forEach(type => {
        drawGauge(type, gauges[type].currentValue);
    });
});
