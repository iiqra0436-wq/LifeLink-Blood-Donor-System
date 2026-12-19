const express = require('express');
const cors = require('cors');
const path = require('path');
const { execFile } = require('child_process');
const Database = require('better-sqlite3');
const bcrypt = require('bcryptjs');
const jwt = require('jsonwebtoken');

const ROOT = path.resolve(__dirname, '..');
const DB_PATH = path.join(ROOT, 'database', 'lifelink.db');
const ENGINE = path.join(ROOT, 'DSA', 'LifeLink.exe');
const SECRET = process.env.JWT_SECRET || 'dev-secret-change-me';
const GROUPS = ['O-', 'O+', 'A-', 'A+', 'B-', 'B+', 'AB-', 'AB+'];
const LOCATIONS = ['H-8', 'I-8', 'I-9', 'I-10', 'G-8', 'G-9', 'G-10', 'F-8', 'F-9', 'F-10', 'Rawalpindi'];
const URGENCY = ['Critical', 'Urgent', 'Normal'];
const STATUSES = ['Pending', 'In-Progress', 'Fulfilled', 'Expired'];

const db = new Database(DB_PATH);
db.pragma('foreign_keys = ON');
db.pragma('busy_timeout = 5000');
db.exec(`
CREATE TABLE IF NOT EXISTS Users (
  user_id INTEGER PRIMARY KEY AUTOINCREMENT,
  email TEXT UNIQUE NOT NULL,
  password_hash TEXT NOT NULL,
  role TEXT NOT NULL CHECK (role IN ('donor','requester','admin')),
  donor_id INTEGER REFERENCES Donors(donor_id)
);
CREATE TABLE IF NOT EXISTS Notifications (
  notification_id INTEGER PRIMARY KEY AUTOINCREMENT,
  request_id INTEGER NOT NULL, donor_id INTEGER NOT NULL,
  message TEXT NOT NULL, created_at TEXT DEFAULT CURRENT_TIMESTAMP
);
CREATE TABLE IF NOT EXISTS StatusHistory (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  request_id INTEGER NOT NULL, before TEXT NOT NULL, after TEXT NOT NULL
);`);

const app = express();
app.use(cors());
app.use(express.json());

const auth = (...roles) => (req, res, next) => {
  try {
    req.user = jwt.verify((req.headers.authorization || '').replace('Bearer ', ''), SECRET);
  } catch { return res.status(401).json({ error: 'Please log in' }); }
  if (roles.length && !roles.includes(req.user.role)) return res.status(403).json({ error: 'Not allowed for your role' });
  next();
};
const bad = (res, msg) => res.status(400).json({ error: msg });

app.get('/api/locations', (_, res) => res.json({ locations: LOCATIONS, groups: GROUPS }));

app.post('/api/register', (req, res) => {
  const { email, password, role } = req.body;
  if (!email || !password || password.length < 6) return bad(res, 'Email and a password of 6+ characters required');
  if (!['donor', 'requester'].includes(role)) return bad(res, 'Role must be donor or requester');
  try {
    db.prepare('INSERT INTO Users (email,password_hash,role) VALUES (?,?,?)')
      .run(email.trim().toLowerCase(), bcrypt.hashSync(password, 10), role);
    res.json({ ok: true });
  } catch { bad(res, 'Email already registered'); }
});

app.post('/api/login', (req, res) => {
  const u = db.prepare('SELECT * FROM Users WHERE email=?').get((req.body.email || '').trim().toLowerCase());
  if (!u || !bcrypt.compareSync(req.body.password || '', u.password_hash)) return res.status(401).json({ error: 'Wrong email or password' });
  const token = jwt.sign({ id: u.user_id, role: u.role }, SECRET, { expiresIn: '8h' });
  res.json({ token, role: u.role, hasProfile: !!u.donor_id });
});

// Donor creates or updates own profile (consent = they submit it themselves)
app.put('/api/donors/me', auth('donor'), (req, res) => {
  const { name, bloodGroup, location, contact, daysSinceDonation, available } = req.body;
  if (!name || !contact || !GROUPS.includes(bloodGroup) || !LOCATIONS.includes(location)) return bad(res, 'Invalid donor details');
  const days = Number.isInteger(daysSinceDonation) && daysSinceDonation >= 0 ? daysSinceDonation : -1;
  const u = db.prepare('SELECT donor_id FROM Users WHERE user_id=?').get(req.user.id);
  if (u.donor_id) {
    db.prepare('UPDATE Donors SET name=?,blood_group=?,location=?,contact=?,days_since_donation=?,available=? WHERE donor_id=?')
      .run(name, bloodGroup, location, contact, days, available ? 1 : 0, u.donor_id);
  } else {
    const r = db.prepare('INSERT INTO Donors (name,blood_group,location,contact,days_since_donation,available) VALUES (?,?,?,?,?,?)')
      .run(name, bloodGroup, location, contact, days, available ? 1 : 0);
    db.prepare('UPDATE Users SET donor_id=? WHERE user_id=?').run(r.lastInsertRowid, req.user.id);
  }
  res.json({ ok: true });
});

app.get('/api/donors/me', auth('donor'), (req, res) => {
  const d = db.prepare('SELECT d.* FROM Donors d JOIN Users u ON u.donor_id=d.donor_id WHERE u.user_id=?').get(req.user.id);
  res.json({ donor: d || null });
});

// Contact is only released by this endpoint; the website asks for confirmation first
app.get('/api/donors/:id/contact', auth('requester', 'admin'), (req, res) => {
  const d = db.prepare('SELECT name,contact FROM Donors WHERE donor_id=?').get(req.params.id);
  if (!d) return res.status(404).json({ error: 'Donor not found' });
  res.json(d);
});

app.post('/api/requests', auth('requester', 'admin'), (req, res) => {
  const { bloodGroup, units, hospital, location, urgency } = req.body;
  if (!GROUPS.includes(bloodGroup) || !LOCATIONS.includes(location) || !URGENCY.includes(urgency) ||
      !hospital || !Number.isInteger(units) || units < 1) return bad(res, 'Invalid request details');
  const r = db.prepare('INSERT INTO BloodRequests (blood_group,hospital,location,urgency,units,status) VALUES (?,?,?,?,?,?)')
    .run(bloodGroup, hospital, location, urgency, units, 'Pending');
  res.json({ id: r.lastInsertRowid });
});

app.get('/api/requests', auth('requester', 'admin'), (_, res) => {
  res.json({ requests: db.prepare(`SELECT * FROM BloodRequests ORDER BY
    CASE urgency WHEN 'Critical' THEN 0 WHEN 'Urgent' THEN 1 ELSE 2 END, request_id`).all() });
});

app.get('/api/requests/:id', auth('requester', 'admin'), (req, res) => {
  const r = db.prepare('SELECT * FROM BloodRequests WHERE request_id=?').get(req.params.id);
  if (!r) return res.status(404).json({ error: 'Request not found' });
  const matches = db.prepare(`SELECT m.donor_id,d.name,d.blood_group,d.location,m.distance_km,m.score
    FROM DonorMatches m JOIN Donors d ON d.donor_id=m.donor_id WHERE m.request_id=? ORDER BY m.distance_km,m.score DESC`).all(req.params.id);
  res.json({ request: r, matches });
});

function setStatus(id, status) {
  const r = db.prepare('SELECT status FROM BloodRequests WHERE request_id=?').get(id);
  if (!r || r.status === status) return;
  db.prepare('UPDATE BloodRequests SET status=? WHERE request_id=?').run(status, id);
  if (status === 'Pending' || status === 'Expired') db.prepare('UPDATE BloodRequests SET selected_donor_id=NULL WHERE request_id=?').run(id);
  db.prepare('INSERT INTO StatusHistory (request_id,before,after) VALUES (?,?,?)').run(id, r.status, status);
}

// Runs the C++ engine and returns its JSON
app.post('/api/requests/:id/match', auth('requester', 'admin'), (req, res) => {
  const id = Number(req.params.id);
  const before = db.prepare('SELECT status FROM BloodRequests WHERE request_id=?').get(id);
  if (!before) return res.status(404).json({ error: 'Request not found' });
  execFile(ENGINE, ['--db', DB_PATH, '--match', String(id)], { timeout: 15000 }, (err, stdout) => {
    let data;
    try { data = JSON.parse(stdout.trim()); } catch { return res.status(500).json({ error: 'Engine failed: ' + (err ? err.message : 'bad output') }); }
    if (data.error) return bad(res, data.error);
    const after = db.prepare('SELECT status FROM BloodRequests WHERE request_id=?').get(id);
    if (after.status !== before.status) {
      db.prepare('INSERT INTO StatusHistory (request_id,before,after) VALUES (?,?,?)').run(id, before.status, after.status);
    }
    res.json(data);
  });
});

app.patch('/api/requests/:id/status', auth('requester', 'admin'), (req, res) => {
  if (!STATUSES.includes(req.body.status)) return bad(res, 'Invalid status');
  setStatus(Number(req.params.id), req.body.status);
  res.json({ ok: true });
});

app.post('/api/requests/:id/undo', auth('requester', 'admin'), (req, res) => {
  const h = db.prepare('SELECT * FROM StatusHistory WHERE request_id=? ORDER BY id DESC LIMIT 1').get(req.params.id);
  if (!h) return bad(res, 'Nothing to undo');
  db.prepare('UPDATE BloodRequests SET status=? WHERE request_id=?').run(h.before, req.params.id);
  if (h.before === 'Pending' || h.before === 'Expired') db.prepare('UPDATE BloodRequests SET selected_donor_id=NULL WHERE request_id=?').run(req.params.id);
  db.prepare('DELETE FROM StatusHistory WHERE id=?').run(h.id);
  res.json({ restoredTo: h.before });
});

app.post('/api/requests/:id/notify', auth('requester', 'admin'), (req, res) => {
  const donor = db.prepare('SELECT donor_id FROM Donors WHERE donor_id=?').get(req.body.donorId);
  const m = db.prepare('SELECT 1 FROM DonorMatches WHERE request_id=? AND donor_id=?').get(req.params.id, req.body.donorId);
  if (!donor || !m) return bad(res, 'Donor is not in this request\'s matches');
  db.prepare('INSERT INTO Notifications (request_id,donor_id,message) VALUES (?,?,?)')
    .run(req.params.id, donor.donor_id, `Blood request #${req.params.id} needs your help. Please contact the requester.`);
  res.json({ ok: true });
});

app.get('/api/notifications/me', auth('donor'), (req, res) => {
  res.json({ notifications: db.prepare(`SELECT n.* FROM Notifications n JOIN Users u ON u.donor_id=n.donor_id
    WHERE u.user_id=? ORDER BY n.notification_id DESC`).all(req.user.id) });
});

app.listen(3001, () => console.log('LifeLink API on http://localhost:3001'));
