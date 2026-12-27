const express = require('express');
const dgram = require('dgram');
const os = require('os');
const path = require('path');

const app = express();
const PORT = 3000;
const DISCOVERY_PORT = 3001;

let clients = [];

app.use(express.json());
app.use(express.static(path.join(__dirname, 'public')));

// SSE Endpoint for real-time UI updates
app.get('/events', (req, res) => {
    res.setHeader('Content-Type', 'text/event-stream');
    res.setHeader('Cache-Control', 'no-cache');
    res.setHeader('Connection', 'keep-alive');
    clients.push(res);
    req.on('close', () => {
        clients = clients.filter(client => client !== res);
    });
});

// Trigger endpoint called by NodeMCU
app.post('/trigger', (req, res) => {
    console.log('Hat trigger received!');
    clients.forEach(client => client.write('data: trigger\n\n'));
    res.status(200).send({ message: 'Trigger received' });
});

app.listen(PORT, () => {
    console.log(`Server running at http://localhost:${PORT}`);
    const interfaces = os.networkInterfaces();
    for (const name of Object.keys(interfaces)) {
        for (const iface of interfaces[name] || []) {
            if (iface.family === 'IPv4' && !iface.internal) {
                console.log(`LAN IP (${name}): ${iface.address}`);
            }
        }
    }
});

// UDP auto-discovery so the NodeMCU finds this PC automatically on ANY Wi-Fi
const udpServer = dgram.createSocket('udp4');

udpServer.on('message', (msg, rinfo) => {
    const text = msg.toString().trim();
    if (text === 'SORTING_HAT_DISCOVER') {
        const reply = Buffer.from(`SORTING_HAT_HERE:${PORT}`);
        udpServer.send(reply, rinfo.port, rinfo.address, (err) => {
            if (err) {
                console.error('Discovery reply error:', err);
            } else {
                console.log(`Auto-discovery replied to NodeMCU at ${rinfo.address}`);
            }
        });
    }
});

udpServer.on('error', (err) => {
    console.error('UDP discovery server error:', err);
});

udpServer.bind(DISCOVERY_PORT, () => {
    console.log(`Auto-discovery listening on UDP port ${DISCOVERY_PORT}`);
});
