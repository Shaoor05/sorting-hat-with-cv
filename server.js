const express = require('express');
const path = require('path');
const app = express();
const PORT = 3000;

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
});