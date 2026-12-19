import { useEffect, useState } from 'react'
import './App.css'

const API_URL = 'http://localhost:3001/api'
const TOKEN_KEY = 'lifelink-token'
const ROLE_KEY = 'lifelink-role'

async function api(path, { token, method = 'GET', body } = {}) {
  let response
  try {
    response = await fetch(`${API_URL}${path}`, {
      method,
      headers: {
        ...(body ? { 'Content-Type': 'application/json' } : {}),
        ...(token ? { Authorization: `Bearer ${token}` } : {}),
      },
      ...(body ? { body: JSON.stringify(body) } : {}),
    })
  } catch {
    throw new Error('Could not reach the API. Check that the backend is running on port 3001.')
  }

  const data = await response.json()
  if (!response.ok) throw new Error(data.error || `Request failed (${response.status})`)
  return data
}

function getSavedSession() {
  const token = localStorage.getItem(TOKEN_KEY)
  const role = localStorage.getItem(ROLE_KEY)
  return token && role ? { token, role } : null
}

function App() {
  const [session, setSession] = useState(getSavedSession)
  const [locations, setLocations] = useState([])
  const [groups, setGroups] = useState([])
  const [authMode, setAuthMode] = useState('login')
  const [authForm, setAuthForm] = useState({
    email: '',
    password: '',
    role: 'donor',
  })
  const [profile, setProfile] = useState({
    name: '',
    bloodGroup: 'O+',
    location: '',
    contact: '',
    daysSinceDonation: '',
    available: true,
  })
  const [requestForm, setRequestForm] = useState({
    bloodGroup: 'O+',
    units: '1',
    hospital: '',
    location: '',
    urgency: 'Normal',
  })
  const [requests, setRequests] = useState([])
  const [notifications, setNotifications] = useState([])
  const [matches, setMatches] = useState({})
  const [contacts, setContacts] = useState({})
  const [busy, setBusy] = useState(false)
  const [error, setError] = useState('')
  const [notice, setNotice] = useState('')

  useEffect(() => {
    api('/locations')
      .then((data) => {
        setLocations(data.locations)
        setGroups(data.groups)
      })
      .catch((err) => setError(err.message))
  }, [])

  useEffect(() => {
    if (!session) return undefined
    let active = true

    async function loadDashboard() {
      setBusy(true)
      try {
        if (session.role === 'donor') {
          const [profileData, notificationData] = await Promise.all([
            api('/donors/me', { token: session.token }),
            api('/notifications/me', { token: session.token }),
          ])
          if (!active) return
          const donor = profileData.donor
          if (donor) {
            setProfile({
              name: donor.name,
              bloodGroup: donor.blood_group,
              location: donor.location,
              contact: donor.contact,
              daysSinceDonation: donor.days_since_donation < 0
                ? ''
                : String(donor.days_since_donation),
              available: Boolean(donor.available),
            })
          }
          setNotifications(notificationData.notifications)
        } else {
          const data = await api('/requests', { token: session.token })
          if (active) setRequests(data.requests)
        }
        if (active) setError('')
      } catch (err) {
        if (active) setError(err.message)
      } finally {
        if (active) setBusy(false)
      }
    }

    loadDashboard()
    return () => {
      active = false
    }
  }, [session])

  async function submitAuth(event) {
    event.preventDefault()
    setBusy(true)
    setError('')
    setNotice('')
    try {
      if (authMode === 'register') {
        await api('/register', {
          method: 'POST',
          body: authForm,
        })
      }
      const result = await api('/login', {
        method: 'POST',
        body: { email: authForm.email, password: authForm.password },
      })
      localStorage.setItem(TOKEN_KEY, result.token)
      localStorage.setItem(ROLE_KEY, result.role)
      setSession({ token: result.token, role: result.role })
      setNotice(authMode === 'register' ? 'Account created. Welcome to LifeLink.' : 'Welcome back.')
    } catch (err) {
      setError(err.message)
    } finally {
      setBusy(false)
    }
  }

  async function saveProfile(event) {
    event.preventDefault()
    setBusy(true)
    setError('')
    setNotice('')
    try {
      await api('/donors/me', {
        token: session.token,
        method: 'PUT',
        body: {
          ...profile,
          name: profile.name.trim(),
          contact: profile.contact.trim(),
          daysSinceDonation: profile.daysSinceDonation === ''
            ? -1
            : Number(profile.daysSinceDonation),
        },
      })
      setNotice('Your donor profile has been saved.')
    } catch (err) {
      setError(err.message)
    } finally {
      setBusy(false)
    }
  }

  async function refreshRequests() {
    const data = await api('/requests', { token: session.token })
    setRequests(data.requests)
  }

  async function createRequest(event) {
    event.preventDefault()
    setBusy(true)
    setError('')
    setNotice('')
    try {
      const result = await api('/requests', {
        token: session.token,
        method: 'POST',
        body: { ...requestForm, units: Number(requestForm.units) },
      })
      await refreshRequests()
      setNotice(`Blood request #${result.id} has been created.`)
      setRequestForm((current) => ({ ...current, hospital: '', units: '1' }))
    } catch (err) {
      setError(err.message)
    } finally {
      setBusy(false)
    }
  }

  async function findMatches(requestId) {
    setBusy(true)
    setError('')
    setNotice('')
    try {
      const result = await api(`/requests/${requestId}/match`, {
        token: session.token,
        method: 'POST',
      })
      setMatches((current) => ({ ...current, [requestId]: result.matches || [] }))
      await refreshRequests()
      setNotice(
        result.matches?.length
          ? `Found ${result.matches.length} eligible donor${result.matches.length === 1 ? '' : 's'}.`
          : 'No eligible matching donors were found.',
      )
    } catch (err) {
      setError(err.message)
    } finally {
      setBusy(false)
    }
  }

  async function revealContact(donorId) {
    if (!window.confirm('Only reveal this donor’s contact details if you need to contact them about this request. Continue?')) return
    setError('')
    try {
      const result = await api(`/donors/${donorId}/contact`, { token: session.token })
      setContacts((current) => ({ ...current, [donorId]: result.contact }))
    } catch (err) {
      setError(err.message)
    }
  }

  async function notifyDonor(requestId, donorId) {
    setError('')
    setNotice('')
    try {
      await api(`/requests/${requestId}/notify`, {
        token: session.token,
        method: 'POST',
        body: { donorId },
      })
      setNotice('Notification added for this donor.')
    } catch (err) {
      setError(err.message)
    }
  }

  function signOut() {
    localStorage.removeItem(TOKEN_KEY)
    localStorage.removeItem(ROLE_KEY)
    setSession(null)
    setRequests([])
    setNotifications([])
    setMatches({})
    setContacts({})
    setError('')
    setNotice('You have signed out.')
  }

  function updateAuth(field, value) {
    setAuthForm((current) => ({ ...current, [field]: value }))
  }

  function updateProfile(field, value) {
    setProfile((current) => ({ ...current, [field]: value }))
  }

  function updateRequest(field, value) {
    setRequestForm((current) => ({ ...current, [field]: value }))
  }

  return (
    <div className="app-shell">
      <header className="topbar">
        <a className="brand" href="/" aria-label="LifeLink home">
          <span className="brand-mark" aria-hidden="true">L</span>
          <span>LifeLink</span>
        </a>
        {session ? (
          <div className="account-actions">
            <span className="role-pill">{session.role}</span>
            <button className="button button-quiet" onClick={signOut} type="button">
              Sign out
            </button>
          </div>
        ) : (
          <span className="topbar-caption">Blood donation, connected</span>
        )}
      </header>

      <main>
        <section className="welcome">
          <p className="eyebrow">A community that gives hope</p>
          <h1>LifeLink Blood Donor System</h1>
          <p className="welcome-copy">
            Connect people who need blood with donors who are ready to help.
          </p>
        </section>

        {error && <div className="message message-error" role="alert">{error}</div>}
        {notice && <div className="message message-success" role="status">{notice}</div>}

        {!session ? (
          <section className="card auth-card">
            <div className="card-heading">
              <div>
                <p className="eyebrow">{authMode === 'login' ? 'Good to see you' : 'Get started'}</p>
                <h2>{authMode === 'login' ? 'Sign in to LifeLink' : 'Create your account'}</h2>
              </div>
              <div className="mode-switch" aria-label="Account action">
                <button
                  className={authMode === 'login' ? 'mode-active' : ''}
                  onClick={() => setAuthMode('login')}
                  type="button"
                >
                  Sign in
                </button>
                <button
                  className={authMode === 'register' ? 'mode-active' : ''}
                  onClick={() => setAuthMode('register')}
                  type="button"
                >
                  Register
                </button>
              </div>
            </div>
            <form className="form-grid" onSubmit={submitAuth}>
              {authMode === 'register' && (
                <label>
                  I want to
                  <select
                    value={authForm.role}
                    onChange={(event) => updateAuth('role', event.target.value)}
                  >
                    <option value="donor">Donate blood</option>
                    <option value="requester">Request blood</option>
                  </select>
                </label>
              )}
              <label>
                Email address
                <input
                  autoComplete="email"
                  onChange={(event) => updateAuth('email', event.target.value)}
                  required
                  type="email"
                  value={authForm.email}
                />
              </label>
              <label>
                Password
                <input
                  autoComplete={authMode === 'register' ? 'new-password' : 'current-password'}
                  minLength={6}
                  onChange={(event) => updateAuth('password', event.target.value)}
                  required
                  type="password"
                  value={authForm.password}
                />
                {authMode === 'register' && <span className="field-hint">Use at least 6 characters.</span>}
              </label>
              <button className="button button-primary form-submit" disabled={busy} type="submit">
                {busy ? 'Please wait…' : authMode === 'login' ? 'Sign in' : 'Create account'}
              </button>
            </form>
          </section>
        ) : session.role === 'donor' ? (
          <div className="dashboard-grid">
            <section className="card">
              <div className="card-heading">
                <div>
                  <p className="eyebrow">Donor dashboard</p>
                  <h2>Your donor profile</h2>
                </div>
                <span className="section-icon" aria-hidden="true">♥</span>
              </div>
              <p className="card-copy">
                Keep your details current so requesters can find a suitable match.
              </p>
              <form className="form-grid" onSubmit={saveProfile}>
                <label>
                  Full name
                  <input
                    autoComplete="name"
                    onChange={(event) => updateProfile('name', event.target.value)}
                    required
                    value={profile.name}
                  />
                </label>
                <div className="field-row">
                  <label>
                    Blood group
                    <select
                      onChange={(event) => updateProfile('bloodGroup', event.target.value)}
                      required
                      value={profile.bloodGroup}
                    >
                      {groups.map((group) => <option key={group}>{group}</option>)}
                    </select>
                  </label>
                  <label>
                    Location
                    <select
                      onChange={(event) => updateProfile('location', event.target.value)}
                      required
                      value={profile.location}
                    >
                      <option value="" disabled>Select location</option>
                      {locations.map((location) => <option key={location}>{location}</option>)}
                    </select>
                  </label>
                </div>
                <label>
                  Contact number
                  <input
                    autoComplete="tel"
                    onChange={(event) => updateProfile('contact', event.target.value)}
                    required
                    value={profile.contact}
                  />
                </label>
                <label>
                  Days since your last donation
                  <input
                    min="0"
                    onChange={(event) => updateProfile('daysSinceDonation', event.target.value)}
                    placeholder="Leave blank if you have never donated"
                    type="number"
                    value={profile.daysSinceDonation}
                  />
                </label>
                <label className="check-row">
                  <input
                    checked={profile.available}
                    onChange={(event) => updateProfile('available', event.target.checked)}
                    type="checkbox"
                  />
                  I’m currently available to donate
                </label>
                <button className="button button-primary" disabled={busy} type="submit">
                  Save donor profile
                </button>
              </form>
            </section>

            <section className="card">
              <div className="card-heading">
                <div>
                  <p className="eyebrow">Stay informed</p>
                  <h2>Notifications</h2>
                </div>
                <span className="count-pill">{notifications.length}</span>
              </div>
              {notifications.length === 0 ? (
                <div className="empty-state">
                  <span className="empty-symbol" aria-hidden="true">✦</span>
                  <h3>You’re all caught up</h3>
                  <p>Request updates will appear here when they’re sent to you.</p>
                </div>
              ) : (
                <ul className="notification-list">
                  {notifications.map((item) => (
                    <li key={item.notification_id}>
                      <span className="notification-dot" aria-hidden="true" />
                      <div>
                        <p>{item.message}</p>
                        <time>{item.created_at}</time>
                      </div>
                    </li>
                  ))}
                </ul>
              )}
            </section>
          </div>
        ) : (
          <div className="dashboard-grid requester-grid">
            <section className="card">
              <div className="card-heading">
                <div>
                  <p className="eyebrow">Requester dashboard</p>
                  <h2>Create a blood request</h2>
                </div>
                <span className="section-icon" aria-hidden="true">+</span>
              </div>
              <p className="card-copy">Share the essential details and we’ll help find compatible donors.</p>
              <form className="form-grid" onSubmit={createRequest}>
                <label>
                  Required blood group
                  <select
                    onChange={(event) => updateRequest('bloodGroup', event.target.value)}
                    value={requestForm.bloodGroup}
                  >
                    {groups.map((group) => <option key={group}>{group}</option>)}
                  </select>
                </label>
                <div className="field-row">
                  <label>
                    Units needed
                    <input
                      min="1"
                      onChange={(event) => updateRequest('units', event.target.value)}
                      required
                      type="number"
                      value={requestForm.units}
                    />
                  </label>
                  <label>
                    Urgency
                    <select
                      onChange={(event) => updateRequest('urgency', event.target.value)}
                      value={requestForm.urgency}
                    >
                      <option>Critical</option>
                      <option>Urgent</option>
                      <option>Normal</option>
                    </select>
                  </label>
                </div>
                <label>
                  Hospital
                  <input
                    onChange={(event) => updateRequest('hospital', event.target.value)}
                    required
                    value={requestForm.hospital}
                  />
                </label>
                <label>
                  Location
                  <select
                    onChange={(event) => updateRequest('location', event.target.value)}
                    required
                    value={requestForm.location}
                  >
                    <option value="" disabled>Select location</option>
                    {locations.map((location) => <option key={location}>{location}</option>)}
                  </select>
                </label>
                <button className="button button-primary" disabled={busy} type="submit">
                  Submit blood request
                </button>
              </form>
            </section>

            <section className="card request-card">
              <div className="card-heading">
                <div>
                  <p className="eyebrow">Track progress</p>
                  <h2>Blood requests</h2>
                </div>
                <span className="count-pill">{requests.length}</span>
              </div>
              {requests.length === 0 ? (
                <div className="empty-state">
                  <span className="empty-symbol" aria-hidden="true">♡</span>
                  <h3>No requests yet</h3>
                  <p>Your submitted requests will be listed here.</p>
                </div>
              ) : (
                <div className="request-list">
                  {requests.map((request) => {
                    const requestMatches = matches[request.request_id]
                    return (
                      <article className="request-item" key={request.request_id}>
                        <div className="request-item-heading">
                          <div>
                            <span className="blood-badge">{request.blood_group}</span>
                            <strong>Request #{request.request_id}</strong>
                          </div>
                          <span className={`status-badge status-${request.status.toLowerCase().replace(/[^a-z]+/g, '-')}`}>
                            {request.status}
                          </span>
                        </div>
                        <p className="request-details">
                          {request.hospital} · {request.location} · {request.units} unit{request.units === 1 ? '' : 's'}
                        </p>
                        <p className="request-urgency">{request.urgency} priority</p>
                        <button
                          className="button button-secondary match-button"
                          disabled={busy || request.status === 'Fulfilled' || request.status === 'Expired'}
                          onClick={() => findMatches(request.request_id)}
                          type="button"
                        >
                          Find compatible donors
                        </button>
                        {requestMatches && (
                          <div className="match-list">
                            <h3>Matching donors <span>{requestMatches.length}</span></h3>
                            {requestMatches.length === 0 ? (
                              <p className="muted-copy">No eligible donors were found for this request.</p>
                            ) : requestMatches.map((match) => {
                              const donorId = match.id ?? match.donor_id
                              const donorName = match.name
                              const bloodGroup = match.bloodGroup ?? match.blood_group
                              const distance = match.distance ?? match.distance_km
                              return (
                                <div className="match-item" key={donorId}>
                                  <div className="match-main">
                                    <strong>{donorName}</strong>
                                    <span>{bloodGroup} · {match.location} · {distance} km away</span>
                                    {match.route && <small>Route: {match.route}</small>}
                                  </div>
                                  <div className="match-actions">
                                    <span className="score-pill">Score {match.score}</span>
                                    {contacts[donorId] ? (
                                      <a className="contact-link" href={`tel:${contacts[donorId]}`}>
                                        {contacts[donorId]}
                                      </a>
                                    ) : (
                                      <button
                                        className="text-button"
                                        onClick={() => revealContact(donorId)}
                                        type="button"
                                      >
                                        Reveal contact
                                      </button>
                                    )}
                                    <button
                                      className="text-button"
                                      onClick={() => notifyDonor(request.request_id, donorId)}
                                      type="button"
                                    >
                                      Notify donor
                                    </button>
                                  </div>
                                </div>
                              )
                            })}
                          </div>
                        )}
                      </article>
                    )
                  })}
                </div>
              )}
            </section>
          </div>
        )}

        {busy && session && <p className="loading-note" role="status">Updating your LifeLink dashboard…</p>}
      </main>

      <footer className="footer">
        <span>LifeLink</span>
        <span>Every donation can make a difference.</span>
      </footer>
    </div>
  )
}

export default App
