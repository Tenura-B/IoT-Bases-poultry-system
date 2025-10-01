# Smart Egg Farm Dashboard

A real-time web dashboard for monitoring and controlling your smart egg farm system. Built with HTML, CSS, JavaScript, and Firebase integration.

## Features

### 📊 Real-time Monitoring
- **Temperature Gauge**: Monitor farm temperature with color-coded status
- **Humidity Gauge**: Track humidity levels with visual indicators
- **NH3 Level Gauge**: Monitor ammonia levels for air quality
- **Feed Weight Gauge**: Track feed container levels

### 🎛️ System Controls
- **Temperature Fan**: Auto/manual control for temperature regulation
- **NH3 Fan**: Automatic ventilation for air quality
- **Water Pump**: Automatic water level management
- **Lighting System**: Smart lighting control based on conditions

### 📱 Modern UI/UX
- **Responsive Design**: Works on desktop, tablet, and mobile
- **Real-time Updates**: Live data from your Arduino system
- **Visual Gauges**: Custom-drawn circular gauges with status indicators
- **Alert System**: Real-time notifications for system events
- **Dark Mode Support**: Automatic dark mode detection

### 🔔 Smart Alerts
- Water level warnings
- Feed container empty alerts
- Environmental threshold notifications
- System status updates

## Setup Instructions

### 1. Firebase Configuration
Update the Firebase configuration in `script.js`:

```javascript
const firebaseConfig = {
    apiKey: "your-api-key",
    authDomain: "your-project.firebaseapp.com",
    databaseURL: "https://your-project-default-rtdb.region.firebasedatabase.app",
    projectId: "your-project-id",
    storageBucket: "your-project.appspot.com",
    messagingSenderId: "123456789012",
    appId: "your-app-id"
};
```

### 2. Firebase Database Structure
Your Firebase Realtime Database should have this structure:

```
{
  "history": {
    "2024-01-15": {
      "10-30-45": {
        "temperature_c": 25.5,
        "humidity_pct": 65.2,
        "nh3_ppm": 15.8,
        "ldr_raw": 0,
        "feed_weight_g": 450.0,
        "water_level": 1,
        "fanTH": false,
        "fanNH3": false,
        "pump": false,
        "light": true
      }
    }
  },
  "controls": {
    "fanTH": {
      "mode": "auto",
      "state": false
    },
    "fanNH3": {
      "mode": "auto", 
      "state": false
    },
    "pump": {
      "mode": "auto",
      "state": false
    },
    "light": {
      "mode": "auto",
      "state": true
    }
  },
  "alerts": {
    "alert_id": {
      "message": "Water level low!",
      "level": "warning",
      "timestamp": 1705312245
    }
  }
}
```

### 3. Arduino Integration
The dashboard is designed to work with your existing Arduino code. Make sure your Arduino is:

1. Connected to WiFi
2. Sending data to Firebase at the correct paths
3. Reading control commands from Firebase

### 4. Web Server Setup
You can serve the dashboard in several ways:

#### Option 1: Local Development
Simply open `index.html` in a web browser for testing.

#### Option 2: Web Server
Upload the files to any web server:
- Apache/Nginx
- GitHub Pages
- Firebase Hosting
- Netlify
- Vercel

#### Option 3: Firebase Hosting (Recommended)
```bash
# Install Firebase CLI
npm install -g firebase-tools

# Login to Firebase
firebase login

# Initialize hosting
firebase init hosting

# Deploy
firebase deploy
```

## File Structure

```
smart-egg-farm-dashboard/
├── index.html          # Main HTML structure
├── styles.css          # CSS styling and animations
├── script.js           # JavaScript functionality
└── README.md           # This file
```

## Customization

### Gauge Thresholds
Modify the thresholds in `script.js`:

```javascript
const gaugeConfigs = {
    temp: {
        min: 0,
        max: 50,
        thresholds: { warning: 30, danger: 35 }
    },
    // ... other gauges
};
```

### Colors and Styling
Update the CSS variables in `styles.css`:

```css
:root {
    --primary-color: #667eea;
    --secondary-color: #764ba2;
    --success-color: #51cf66;
    --warning-color: #ffd43b;
    --danger-color: #ff6b6b;
}
```

### Update Intervals
Modify the Firebase listener intervals in `script.js`:

```javascript
// Adjust how often data is fetched
const latestDataRef = database.ref('/history').orderByKey().limitToLast(1);
```

## Browser Compatibility

- Chrome 60+
- Firefox 55+
- Safari 12+
- Edge 79+

## Mobile Support

The dashboard is fully responsive and works on:
- iOS Safari
- Android Chrome
- Mobile Firefox
- Other modern mobile browsers

## Troubleshooting

### Connection Issues
1. Check Firebase configuration
2. Verify database rules allow read/write access
3. Check browser console for errors
4. Ensure Arduino is connected and sending data

### Gauge Display Issues
1. Clear browser cache
2. Check JavaScript console for errors
3. Verify canvas element dimensions

### Control Issues
1. Check Firebase database rules
2. Verify control paths match Arduino expectations
3. Check network connectivity

## Security Notes

- Update Firebase configuration with your actual credentials
- Set up proper Firebase security rules
- Consider implementing user authentication for production use
- Use HTTPS in production environments

## Support

For issues or questions:
1. Check the browser console for error messages
2. Verify Firebase database structure matches expected format
3. Ensure Arduino system is properly configured
4. Check network connectivity and Firebase project settings

## License

This project is open source and available under the MIT License.
