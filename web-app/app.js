import { initializeApp } from 'https://www.gstatic.com/firebasejs/10.14.1/firebase-app.js';
import { getAuth, signInWithEmailAndPassword } from 'https://www.gstatic.com/firebasejs/10.14.1/firebase-auth.js';

// Paste your own values from Firebase console > Project settings
const auth = getAuth(initializeApp({
  apiKey: 'YOUR_API_KEY',
  authDomain: 'YOUR_PROJECT.firebaseapp.com',
  projectId: 'YOUR_PROJECT',
}));

const $ = id => document.getElementById(id);
const show = text => { $('status').textContent = text; };
let busy = false;

async function verify(token) {
  if (busy) return;
  busy = true;
  try {
    const res = await fetch('/verify', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ token, idToken: await auth.currentUser.getIdToken() }),
    });
    show(res.ok ? 'ACCESS APPROVED' : 'ACCESS DENIED');
  } catch {
    show('Cannot reach the server');
  }
  setTimeout(() => { busy = false; }, 3000);
}

$('signin').onclick = async () => {
  try {
    await signInWithEmailAndPassword(auth, $('email').value, $('password').value);
    $('login').hidden = true;
    show('Scan the QR code on the lock');
    new Html5QrcodeScanner('reader', { fps: 10, qrbox: 220 }).render(verify);
  } catch {
    show('Sign-in failed');
  }
};
