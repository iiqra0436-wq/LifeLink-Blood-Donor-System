PRAGMA foreign_keys = ON;

-- 1. Donors
CREATE TABLE IF NOT EXISTS Donors (
    donor_id INTEGER PRIMARY KEY,
    name TEXT NOT NULL,
    blood_group TEXT NOT NULL,
    location TEXT NOT NULL,
    contact TEXT NOT NULL,
    days_since_donation INTEGER DEFAULT -1,
    available INTEGER DEFAULT 1
);

-- 2. Blood Requests
CREATE TABLE IF NOT EXISTS BloodRequests (
    request_id INTEGER PRIMARY KEY,
    blood_group TEXT NOT NULL,
    hospital TEXT NOT NULL,
    location TEXT NOT NULL,
    urgency TEXT NOT NULL,
    units INTEGER NOT NULL,
    status TEXT DEFAULT 'Pending',
    selected_donor_id INTEGER,

    FOREIGN KEY (selected_donor_id)
        REFERENCES Donors(donor_id)
);

-- 3. Donation History
CREATE TABLE IF NOT EXISTS DonationHistory (
    donation_id INTEGER PRIMARY KEY AUTOINCREMENT,
    donor_id INTEGER NOT NULL,
    donation_date TEXT NOT NULL,

    FOREIGN KEY (donor_id)
        REFERENCES Donors(donor_id)
);

-- 4. Locations
CREATE TABLE IF NOT EXISTS Locations (
    location_id INTEGER PRIMARY KEY AUTOINCREMENT,
    location_name TEXT UNIQUE NOT NULL
);

-- 5. Routes
CREATE TABLE IF NOT EXISTS Routes (
    route_id INTEGER PRIMARY KEY AUTOINCREMENT,
    source_id INTEGER NOT NULL,
    destination_id INTEGER NOT NULL,
    distance_km INTEGER NOT NULL,

    FOREIGN KEY (source_id)
        REFERENCES Locations(location_id),

    FOREIGN KEY (destination_id)
        REFERENCES Locations(location_id)
);

-- 6. Donor Matches
CREATE TABLE IF NOT EXISTS DonorMatches (
    match_id INTEGER PRIMARY KEY AUTOINCREMENT,
    request_id INTEGER NOT NULL,
    donor_id INTEGER NOT NULL,
    distance_km INTEGER NOT NULL,
    score INTEGER NOT NULL,

    FOREIGN KEY (request_id)
        REFERENCES BloodRequests(request_id),

    FOREIGN KEY (donor_id)
        REFERENCES Donors(donor_id)
);