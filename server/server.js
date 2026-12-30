require('dotenv').config();
const crypto = require('crypto');
const path = require('path');
const express = require('express');
const admin = require('firebase-admin');

admin.initializeApp({
  credential: admin.credential.cert(require('./serviceAccountKey.json')),
  databaseURL: process.env.DATABASE_URL,
});

const allowed = (process.env.ALLOWED_EMAILS || '').split(',').map(e => e.trim().toLowerCase());
const app = express();
app.use(express.json());
app.use(express.static(path.join(__dirname, '../web-app')));

let current = null; // one door, so one active token at a time

function deviceOnly(req, res, next) {
  if (!process.env.DEVICE_KEY || req.get('x-device-key') !== process.env.DEVICE_KEY) {
    return res.sendStatus(401);
  }
  next();
}

const alive = token => current && current.token === token && Date.now() < current.expires;

app.post('/device/challenge', deviceOnly, (req, res) => {
  // 20 uppercase hex characters fit the sketch's version 1 QR code
  current = { token: crypto.randomBytes(10).toString('hex').toUpperCase(), expires: Date.now() + 60000, approved: false };
  res.status(201).json({ challenge: current.token });
});

app.get('/device/status', deviceOnly, (req, res) => {
  if (!alive(req.query.challenge)) return res.json({ status: 'EXPIRED' });
  if (!current.approved) return res.json({ status: 'WAITING' });
  current = null; // each approval works once
  res.json({ status: 'GRANTED' });
});

app.post('/verify', async (req, res) => {
  try {
    const { token, idToken } = req.body;
    const user = await admin.auth().verifyIdToken(idToken);
    const ok = allowed.includes((user.email || '').toLowerCase()) && !!alive(token);
    if (ok) current.approved = true;
    admin.database().ref('logs').push({ email: user.email || null, approved: ok, time: Date.now() })
      .catch(console.error);
    res.status(ok ? 200 : 403).json({ approved: ok });
  } catch (err) {
    res.status(401).json({ approved: false });
  }
});

app.listen(process.env.PORT || 3000, () => console.log('Server running'));
