#include <iostream>
#include <string>
#include <fstream>
#include <sstream>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include "../sqlite/sqlite3.h"

using namespace std;

string trim(string s)
{
    int start = 0;
    int end = (int)s.length() - 1;
    while (start <= end && isspace((unsigned char)s[start])) start++;
    while (end >= start && isspace((unsigned char)s[end])) end--;
    if (start > end) return "";
    return s.substr(start, end - start + 1);
}

string upper(string s)
{
    for (int i = 0; i < (int)s.length(); i++)
        s[i] = (char)toupper((unsigned char)s[i]);
    return s;
}

bool readText(string message, string& value)
{
    cout << message;
    if (!getline(cin, value)) return false;
    value = trim(value);
    return true;
}

bool readNumber(string message, int& value, bool allowZero = false)
{
    string input;
    while (readText(message, input))
    {
        bool valid = !input.empty();
        int number = 0;
        for (char c : input)
        {
            if (c < '0' || c > '9') { valid = false; break; }
            int digit = c - '0';
            if (number > (1000000 - digit) / 10) { valid = false; break; }
            number = number * 10 + digit;
        }
        if (valid && (allowZero || number > 0)) { value = number; return true; }
        cout << "Invalid number. Try again.\n";
    }
    return false;
}

const string GROUPS[8] = {"O-", "O+", "A-", "A+", "B-", "B+", "AB-", "AB+"};

bool validGroup(string group)
{
    for (int i = 0; i < 8; i++)
        if (GROUPS[i] == group) return true;
    return false;
}

bool compatible(string donor, string patient)
{
    if (!validGroup(donor) || !validGroup(patient)) return false;
    if (donor.back() == '+' && patient.back() == '-') return false;
    string d = donor.substr(0, donor.length() - 1);
    string p = patient.substr(0, patient.length() - 1);
    if (d == "O") return true;
    if (d == "A") return p == "A" || p == "AB";
    if (d == "B") return p == "B" || p == "AB";
    return p == "AB";
}

string region(string location)
{
    return upper(location) == "RAWALPINDI" ? "Rawalpindi" : "Islamabad";
}

bool validDate(string date)
{
    if (date.length() != 10 || date[4] != '-' || date[7] != '-') return false;
    for (int i = 0; i < 10; i++)
    {
        if (i == 4 || i == 7) continue;
        if (!isdigit((unsigned char)date[i])) return false;
    }
    int year = stoi(date.substr(0, 4));
    int month = stoi(date.substr(5, 2));
    int day = stoi(date.substr(8, 2));
    if (year < 1900 || month < 1 || month > 12) return false;
    int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool leap = year % 400 == 0 || (year % 4 == 0 && year % 100 != 0);
    if (leap) days[1] = 29;
    return day >= 1 && day <= days[month - 1];
}

int daysBetween(string date)
{
    if (!validDate(date)) return -1;
    tm donation = {};
    donation.tm_year = stoi(date.substr(0, 4)) - 1900;
    donation.tm_mon = stoi(date.substr(5, 2)) - 1;
    donation.tm_mday = stoi(date.substr(8, 2));
    donation.tm_hour = 12;
    donation.tm_isdst = -1;
    time_t donationTime = mktime(&donation);
    time_t currentTime = time(NULL);
    if (donationTime == (time_t)-1 || donationTime > currentTime) return -1;
    return (int)(difftime(currentTime, donationTime) / 86400);
}

string escapeJson(string s)
{
    string result;
    for (unsigned char c : s)
    {
        if (c == '"' || c == '\\') { result += '\\'; result += (char)c; }
        else if (c == '\n') result += "\\n";
        else if (c == '\r') result += "\\r";
        else if (c == '\t') result += "\\t";
        else if (c < 32) result += '?';
        else result += (char)c;
    }
    return result;
}

class Database
{
private:
    sqlite3* db;

public:
    Database() { db = NULL; }
    ~Database() { if (db != NULL) sqlite3_close(db); }

    bool connect(string path = "../database/lifelink.db", bool quiet = false)
    {
        if (sqlite3_open(path.c_str(), &db) != SQLITE_OK)
        {
            cerr << "Database connection failed.\n";
            return false;
        }
        sqlite3_exec(db, "PRAGMA foreign_keys = ON;", NULL, NULL, NULL);
        sqlite3_busy_timeout(db, 5000);

        sqlite3_stmt* st = NULL;
        bool ok = sqlite3_prepare_v2(db, "SELECT donor_id FROM Donors LIMIT 1",
                                     -1, &st, NULL) == SQLITE_OK;
        if (st) sqlite3_finalize(st);
        if (!ok)
        {
            cerr << "Missing tables. Run database/schema.sql first.\n";
            return false;
        }
        if (!quiet) cout << "Database connected successfully!\n";
        return true;
    }

    bool execute(string query)
    {
        char* error = NULL;
        int result = sqlite3_exec(db, query.c_str(), NULL, NULL, &error);
        if (result != SQLITE_OK)
        {
            cerr << "SQLite Error: " << (error ? error : "Unknown") << endl;
            sqlite3_free(error);
            return false;
        }
        return true;
    }

    bool prepare(string query, sqlite3_stmt*& statement)
    {
        statement = NULL;
        if (sqlite3_prepare_v2(db, query.c_str(), -1, &statement, NULL) == SQLITE_OK)
            return true;
        cerr << "SQLite Error: " << sqlite3_errmsg(db) << endl;
        return false;
    }
};

void bindText(sqlite3_stmt* statement, int index, string value)
{
    sqlite3_bind_text(statement, index, value.c_str(), -1, SQLITE_TRANSIENT);
}

string columnText(sqlite3_stmt* statement, int index)
{
    const unsigned char* value = sqlite3_column_text(statement, index);
    return value ? (const char*)value : "";
}

class DonationNode
{
public:
    string date;
    DonationNode* previous;
    DonationNode* next;
    DonationNode(string d) { date = d; previous = NULL; next = NULL; }
};

class Donor
{
public:
    int id;
    int daysSinceDonation;
    string name, bloodGroup, location, contact;
    bool available, hasDonated;
    DonationNode* donationHead;
    DonationNode* donationTail;
    Donor* next;

    Donor(int i, string n, string bg, string loc, string c, int days)
    {
        id = i; name = n; bloodGroup = bg; location = loc; contact = c;
        daysSinceDonation = days;
        hasDonated = days >= 0;
        available = true;
        donationHead = NULL; donationTail = NULL; next = NULL;
    }

    ~Donor()
    {
        while (donationHead != NULL)
        {
            DonationNode* temp = donationHead;
            donationHead = donationHead->next;
            delete temp;
        }
    }

    void addDonation(string date)
    {
        DonationNode* node = new DonationNode(date);
        node->previous = donationTail;
        if (donationTail != NULL) donationTail->next = node;
        else donationHead = node;
        donationTail = node;
        daysSinceDonation = 0;
        hasDonated = true;
    }

    void display()
    {
        cout << "\nID: " << id;
        cout << "\nName: " << name;
        cout << "\nBlood Group: " << bloodGroup;
        cout << "\nLocation: " << location;
        cout << "\nContact: " << contact;
        cout << "\nAvailable: " << (available ? "Yes" : "No");
        cout << "\nDays Since Donation: " << daysSinceDonation;
        cout << "\n----------------------\n";
    }
};

class DonorList
{
private:
    Donor* head;
    Donor* tail;

public:
    DonorList() { head = NULL; tail = NULL; }

    ~DonorList()
    {
        while (head != NULL)
        {
            Donor* temp = head;
            head = head->next;
            delete temp;
        }
    }

    Donor* findDonor(int id)
    {
        for (Donor* t = head; t != NULL; t = t->next)
            if (t->id == id) return t;
        return NULL;
    }

    Donor* addDonor(int id, string name, string bg, string location,
                    string contact, int days)
    {
        if (findDonor(id) != NULL) return NULL;
        Donor* donor = new Donor(id, name, bg, location, contact, days);
        if (head == NULL) head = tail = donor;
        else { tail->next = donor; tail = donor; }
        return donor;
    }

    Donor* getHead() { return head; }

    void displayDonors()
    {
        if (head == NULL) { cout << "No donors registered.\n"; return; }
        for (Donor* t = head; t != NULL; t = t->next) t->display();
    }

    void displayHistory(int id)
    {
        Donor* donor = findDonor(id);
        if (donor == NULL) { cout << "Donor not found.\n"; return; }
        if (donor->donationHead == NULL) { cout << "No donation history.\n"; return; }

        cout << "\nOldest First:\n";
        for (DonationNode* t = donor->donationHead; t != NULL; t = t->next)
            cout << t->date << endl;

        cout << "\nNewest First:\n";
        for (DonationNode* t = donor->donationTail; t != NULL; t = t->previous)
            cout << t->date << endl;
    }
};

class CandidateNode
{
public:
    Donor* donor;
    CandidateNode* next;
    CandidateNode(Donor* d) { donor = d; next = NULL; }
};

class CandidateList
{
private:
    CandidateNode* head;
    CandidateNode* tail;

public:
    CandidateList() { head = tail = NULL; }

    ~CandidateList()
    {
        while (head != NULL)
        {
            CandidateNode* temp = head;
            head = head->next;
            delete temp;
        }
    }

    void add(Donor* donor)
    {
        CandidateNode* node = new CandidateNode(donor);
        if (head == NULL) head = tail = node;
        else { tail->next = node; tail = node; }
    }

    CandidateNode* getHead() { return head; }
};

class BSTNode
{
public:
    Donor* donor;
    BSTNode* left;
    BSTNode* right;
    BSTNode(Donor* d) { donor = d; left = right = NULL; }
};

class DonorBST
{
private:
    BSTNode* root;

    string key(Donor* donor) { return donor->bloodGroup + "|" + region(donor->location); }

    BSTNode* insert(BSTNode* node, Donor* donor)
    {
        if (node == NULL) return new BSTNode(donor);

        if (key(donor) < key(node->donor) ||
            (key(donor) == key(node->donor) && donor->id < node->donor->id))
            node->left = insert(node->left, donor);
        else
            node->right = insert(node->right, donor);

        return node;
    }

    void collect(BSTNode* node, string searchKey, CandidateList& candidates)
    {
        if (node == NULL) return;
        string nodeKey = key(node->donor);
        if (searchKey <= nodeKey) collect(node->left, searchKey, candidates);
        if (searchKey == nodeKey) candidates.add(node->donor);
        if (searchKey >= nodeKey) collect(node->right, searchKey, candidates);
    }

    void clear(BSTNode* node)
    {
        if (node == NULL) return;
        clear(node->left);
        clear(node->right);
        delete node;
    }

public:
    DonorBST() { root = NULL; }
    ~DonorBST() { clear(root); }

    void addDonor(Donor* donor) { root = insert(root, donor); }

    void searchAllLocations(string group, CandidateList& candidates)
    {
        collect(root, group + "|Islamabad", candidates);
        collect(root, group + "|Rawalpindi", candidates);
    }
};

class Graph
{
public:
    static const int MAX = 20;
    static const int INF = 999999;

private:
    int matrix[MAX][MAX];
    string locations[MAX];
    int count;

public:
    Graph()
    {
        count = 0;
        for (int i = 0; i < MAX; i++)
            for (int j = 0; j < MAX; j++) matrix[i][j] = 0;
    }

    int getIndex(string location)
    {
        location = upper(trim(location));
        for (int i = 0; i < count; i++)
            if (upper(locations[i]) == location) return i;
        return -1;
    }

    void addLocation(string location)
    {
        if (count >= MAX || getIndex(location) != -1) return;
        locations[count++] = location;
    }

    string getLocation(int index)
    {
        if (index < 0 || index >= count) return "";
        return locations[index];
    }

    void addEdge(string source, string destination, int distance)
    {
        int i = getIndex(source);
        int j = getIndex(destination);
        if (i == -1 || j == -1 || i == j || distance <= 0) return;
        matrix[i][j] = distance;
        matrix[j][i] = distance;
    }

    bool dijkstra(string source, int distance[], int parent[])
    {
        int start = getIndex(source);
        if (start == -1) return false;

        bool visited[MAX];
        for (int i = 0; i < count; i++)
        {
            visited[i] = false;
            distance[i] = INF;
            parent[i] = -1;
        }
        distance[start] = 0;

        for (int k = 0; k < count; k++)
        {
            int u = -1;
            for (int i = 0; i < count; i++)
                if (!visited[i] && (u == -1 || distance[i] < distance[u])) u = i;

            if (u == -1 || distance[u] == INF) break;
            visited[u] = true;

            for (int v = 0; v < count; v++)
            {
                if (matrix[u][v] > 0 && !visited[v] &&
                    distance[u] + matrix[u][v] < distance[v])
                {
                    distance[v] = distance[u] + matrix[u][v];
                    parent[v] = u;
                }
            }
        }
        return true;
    }

    string getPath(int parent[], int target)
    {
        int route[MAX];
        int size = 0;
        while (target >= 0 && size < MAX)
        {
            route[size++] = target;
            target = parent[target];
        }
        string result;
        for (int i = size - 1; i >= 0; i--)
        {
            if (!result.empty()) result += " -> ";
            result += locations[route[i]];
        }
        return result;
    }

    void displayGraph()
    {
        cout << "\n===== LOCATION GRAPH =====\n";
        for (int i = 0; i < count; i++)
        {
            cout << locations[i] << " -> ";
            for (int j = 0; j < count; j++)
                if (matrix[i][j] > 0)
                    cout << locations[j] << "(" << matrix[i][j] << " km) ";
            cout << endl;
        }
    }

    void displayDistances(string source)
    {
        int distance[MAX];
        int parent[MAX];
        if (!dijkstra(source, distance, parent))
        {
            cout << "Invalid source location.\n";
            return;
        }
        cout << "\n===== SHORTEST DISTANCES =====\n";
        for (int i = 0; i < count; i++)
        {
            cout << source << " -> " << locations[i];
            if (distance[i] == INF) cout << " = No Route\n";
            else
            {
                cout << " = " << distance[i] << " km\n";
                cout << "Path: " << getPath(parent, i) << endl;
            }
        }
    }
};

struct Request
{
    int id;
    int units;
    int selectedDonorID;
    string bloodGroup, location, hospital, urgency, status;
    bool queued;
    Request* next;
    Request* queueNext;

    Request(int i, string bg, string loc, string h, string u, int amount)
    {
        id = i; bloodGroup = bg; location = loc; hospital = h;
        urgency = u; units = amount;
        status = "Pending";
        selectedDonorID = -1;
        queued = false;
        next = NULL; queueNext = NULL;
    }
};

class RequestStore
{
private:
    Request* head;
    Request* tail;

public:
    RequestStore() { head = tail = NULL; }

    ~RequestStore()
    {
        while (head != NULL)
        {
            Request* temp = head;
            head = head->next;
            delete temp;
        }
    }

    Request* find(int id)
    {
        for (Request* t = head; t != NULL; t = t->next)
            if (t->id == id) return t;
        return NULL;
    }

    Request* add(int id, string bg, string loc, string hospital,
                 string urgency, int units)
    {
        if (find(id) != NULL) return NULL;
        Request* request = new Request(id, bg, loc, hospital, urgency, units);
        if (head == NULL) head = tail = request;
        else { tail->next = request; tail = request; }
        return request;
    }

    void clearSelectedDonor(int donorID)
    {
        for (Request* t = head; t != NULL; t = t->next)
            if (t->selectedDonorID == donorID) t->selectedDonorID = -1;
    }

    void display()
    {
        cout << "\n===== BLOOD REQUESTS =====\n";
        if (head == NULL) { cout << "No requests available.\n"; return; }

        for (Request* t = head; t != NULL; t = t->next)
        {
            cout << "\nRequest ID: " << t->id;
            cout << "\nBlood Group: " << t->bloodGroup;
            cout << "\nHospital: " << t->hospital;
            cout << "\nLocation: " << t->location;
            cout << "\nUrgency: " << t->urgency;
            cout << "\nUnits: " << t->units;
            cout << "\nStatus: " << t->status;
            cout << "\nSelected Donor: ";
            if (t->selectedDonorID == -1) cout << "Not Selected";
            else cout << t->selectedDonorID;
            cout << "\n---------------------\n";
        }
    }
};

class RequestQueue
{
private:
    Request* front[3];
    Request* rear[3];

    int urgencyIndex(string urgency)
    {
        if (urgency == "Critical") return 0;
        if (urgency == "Urgent") return 1;
        return 2;
    }

public:
    RequestQueue() { for (int i = 0; i < 3; i++) front[i] = rear[i] = NULL; }

    void enqueue(Request* request)
    {
        if (request == NULL || request->queued) return;
        int index = urgencyIndex(request->urgency);
        request->queueNext = NULL;
        if (rear[index] == NULL) front[index] = rear[index] = request;
        else { rear[index]->queueNext = request; rear[index] = request; }
        request->queued = true;
    }

    bool remove(Request* request)
    {
        if (request == NULL || !request->queued) return false;
        int index = urgencyIndex(request->urgency);
        Request* current = front[index];
        Request* previous = NULL;

        while (current != NULL)
        {
            if (current == request)
            {
                if (previous != NULL) previous->queueNext = current->queueNext;
                else front[index] = current->queueNext;
                if (rear[index] == current) rear[index] = previous;
                current->queueNext = NULL;
                current->queued = false;
                return true;
            }
            previous = current;
            current = current->queueNext;
        }
        return false;
    }

    Request* dequeue()
    {
        for (int i = 0; i < 3; i++)
        {
            if (front[i] != NULL)
            {
                Request* request = front[i];
                front[i] = request->queueNext;
                if (front[i] == NULL) rear[i] = NULL;
                request->queueNext = NULL;
                request->queued = false;
                return request;
            }
        }
        return NULL;
    }

    void display()
    {
        cout << "\n===== REQUEST QUEUES =====\n";
        bool found = false;
        for (int i = 0; i < 3; i++)
        {
            for (Request* t = front[i]; t != NULL; t = t->queueNext)
            {
                found = true;
                cout << "ID: " << t->id << " | Group: " << t->bloodGroup
                     << " | Urgency: " << t->urgency
                     << " | Location: " << t->location << endl;
            }
        }
        if (!found) cout << "No pending requests.\n";
    }
};

struct StatusNode
{
    Request* request;
    string previousStatus, newStatus;
    int previousDonor;
    StatusNode* next;

    StatusNode(Request* r, string oldStatus, string newValue, int donor, StatusNode* n)
    {
        request = r; previousStatus = oldStatus; newStatus = newValue;
        previousDonor = donor; next = n;
    }
};

class StatusStack
{
private:
    StatusNode* top;

public:
    StatusStack() { top = NULL; }

    ~StatusStack()
    {
        while (top != NULL)
        {
            StatusNode* temp = top;
            top = top->next;
            delete temp;
        }
    }

    void push(Request* request, string oldStatus, string newStatus, int previousDonor)
    {
        top = new StatusNode(request, oldStatus, newStatus, previousDonor, top);
    }

    bool pop(Request*& request, string& previousStatus, int& previousDonor)
    {
        if (top == NULL) return false;
        StatusNode* temp = top;
        request = temp->request;
        previousStatus = temp->previousStatus;
        previousDonor = temp->previousDonor;
        top = top->next;
        delete temp;
        return true;
    }

    void display()
    {
        if (top == NULL) { cout << "No status history.\n"; return; }
        for (StatusNode* t = top; t != NULL; t = t->next)
            cout << "Request " << t->request->id << ": " << t->previousStatus
                 << " -> " << t->newStatus << endl;
    }
};

class NotificationNode
{
public:
    int requestID, donorID;
    NotificationNode* next;
    NotificationNode(int request, int donor) { requestID = request; donorID = donor; next = NULL; }
};

class NotificationQueue
{
private:
    NotificationNode* front;
    NotificationNode* rear;

public:
    NotificationQueue() { front = rear = NULL; }

    ~NotificationQueue()
    {
        while (front != NULL)
        {
            NotificationNode* temp = front;
            front = front->next;
            delete temp;
        }
    }

    void enqueue(int request, int donor)
    {
        NotificationNode* node = new NotificationNode(request, donor);
        if (rear == NULL) front = rear = node;
        else { rear->next = node; rear = node; }
    }

    bool sendNext()
    {
        if (front == NULL) return false;
        NotificationNode* temp = front;
        cout << "Simulated notification to Donor " << temp->donorID
             << " for Request " << temp->requestID << endl;
        front = front->next;
        if (front == NULL) rear = NULL;
        delete temp;
        return true;
    }
};

class MatchNode
{
public:
    Donor* donor;
    int score, distance;
    bool exactMatch;
    string route;
    MatchNode* previous;
    MatchNode* next;

    MatchNode(Donor* d, int s, int dist, bool exact, string r)
    {
        donor = d; score = s; distance = dist; exactMatch = exact; route = r;
        previous = next = NULL;
    }
};

class MatchList
{
private:
    MatchNode* head;
    MatchNode* tail;
    MatchNode* pageStart;
    int total, pageNumber;

public:
    MatchList() { head = tail = pageStart = NULL; total = 0; pageNumber = 0; }
    ~MatchList() { clear(); }

    void clear()
    {
        while (head != NULL)
        {
            MatchNode* temp = head;
            head = head->next;
            delete temp;
        }
        tail = pageStart = NULL;
        total = 0;
        pageNumber = 0;
    }

    void add(Donor* donor, int score, int distance, bool exact, string route)
    {
        MatchNode* node = new MatchNode(donor, score, distance, exact, route);
        if (head == NULL) head = tail = pageStart = node;
        else { node->previous = tail; tail->next = node; tail = node; }
        total++;
    }

    int size() { return total; }
    MatchNode* getHead() { return head; }

    bool remove(int id)
    {
        for (MatchNode* temp = head; temp != NULL; temp = temp->next)
        {
            if (temp->donor->id == id)
            {
                if (temp->previous != NULL) temp->previous->next = temp->next;
                else head = temp->next;
                if (temp->next != NULL) temp->next->previous = temp->previous;
                else tail = temp->previous;
                delete temp;
                total--;
                pageStart = head;
                pageNumber = 0;
                return true;
            }
        }
        return false;
    }

    void display()
    {
        if (pageStart == NULL) { cout << "No eligible matching donors.\n"; return; }

        cout << "\n===== MATCHING DONORS =====\n";
        cout << "Page: " << pageNumber + 1 << endl;

        MatchNode* temp = pageStart;
        for (int i = 0; i < 3 && temp != NULL; i++)
        {
            // contact number is intentionally NOT shown here (privacy);
            // it is shown only after a donor is selected (option 23)
            cout << "\nID: " << temp->donor->id;
            cout << "\nName: " << temp->donor->name;
            cout << "\nBlood Group: " << temp->donor->bloodGroup;
            cout << "\nLocation: " << temp->donor->location;
            cout << "\nScore: " << temp->score;
            cout << "\nMatching: " << (temp->exactMatch ? "Exact" : "Compatible");
            cout << "\nDistance: " << temp->distance << " km";
            cout << "\nRoute: " << temp->route;
            cout << "\n---------------------\n";
            temp = temp->next;
        }
        cout << "Total Matches: " << total << endl;
    }

    void nextPage()
    {
        if (pageStart == NULL) return;
        MatchNode* temp = pageStart;
        for (int i = 0; i < 3 && temp != NULL; i++) temp = temp->next;
        if (temp == NULL) { cout << "Already on last page.\n"; return; }
        pageStart = temp;
        pageNumber++;
        display();
    }

    void previousPage()
    {
        if (pageNumber == 0) { cout << "Already on first page.\n"; return; }
        MatchNode* temp = pageStart;
        for (int i = 0; i < 3 && temp != NULL; i++) temp = temp->previous;
        pageStart = temp == NULL ? head : temp;
        pageNumber--;
        display();
    }

    void exportJson(int requestID)
    {
        cout << "{\"requestId\":" << requestID << ",\"matches\":[";
        bool first = true;

        for (MatchNode* temp = head; temp != NULL; temp = temp->next)
        {
            if (!first) cout << ",";
            first = false;

            cout << "{\"id\":" << temp->donor->id
                 << ",\"name\":\"" << escapeJson(temp->donor->name)
                 << "\",\"bloodGroup\":\"" << temp->donor->bloodGroup
                 << "\",\"location\":\"" << escapeJson(temp->donor->location)
                 << "\",\"distance\":" << temp->distance
                 << ",\"score\":" << temp->score
                 << ",\"exact\":" << (temp->exactMatch ? "true" : "false")
                 << ",\"route\":\"" << escapeJson(temp->route) << "\"}";
        }
        cout << "]}\n";
    }
};

class RankingNode
{
public:
    Donor* donor;
    int score, distance;
    bool exactMatch;
    string route;
    RankingNode* left;
    RankingNode* right;

    RankingNode(Donor* d, int s, int dist, bool exact, string r)
    {
        donor = d; score = s; distance = dist; exactMatch = exact; route = r;
        left = right = NULL;
    }
};

class RankingBST
{
private:
    RankingNode* root;

    RankingNode* insert(RankingNode* node, Donor* donor, int score,
                        int distance, bool exact, string route)
    {
        if (node == NULL) return new RankingNode(donor, score, distance, exact, route);

        if (distance > node->distance ||
            (distance == node->distance && score < node->score))
            node->left = insert(node->left, donor, score, distance, exact, route);
        else
            node->right = insert(node->right, donor, score, distance, exact, route);

        return node;
    }

    void reverseInOrder(RankingNode* node, MatchList& matches)
    {
        if (node == NULL) return;
        reverseInOrder(node->right, matches);
        matches.add(node->donor, node->score, node->distance, node->exactMatch, node->route);
        reverseInOrder(node->left, matches);
    }

    void clear(RankingNode* node)
    {
        if (node == NULL) return;
        clear(node->left);
        clear(node->right);
        delete node;
    }

public:
    RankingBST() { root = NULL; }
    ~RankingBST() { clear(root); }

    void add(Donor* donor, int score, int distance, bool exact, string route)
    {
        root = insert(root, donor, score, distance, exact, route);
    }

    void writeResults(MatchList& matches) { reverseInOrder(root, matches); }
};

class Huffman
{
private:
    struct Node
    {
        uint64_t frequency;
        int symbol, left, right;
        bool active;
        Node() { frequency = 0; symbol = -1; left = right = -1; active = false; }
    };

    static int buildTree(uint64_t freq[], Node nodes[], int& count)
    {
        count = 0;
        int active = 0;

        for (int i = 0; i < 256; i++)
        {
            if (freq[i] == 0) continue;
            nodes[count].frequency = freq[i];
            nodes[count].symbol = i;
            nodes[count].active = true;
            count++;
            active++;
        }

        while (active > 1)
        {
            int first = -1, second = -1;
            for (int i = 0; i < count; i++)
            {
                if (!nodes[i].active) continue;
                if (first == -1 || nodes[i].frequency < nodes[first].frequency)
                {
                    second = first;
                    first = i;
                }
                else if (second == -1 || nodes[i].frequency < nodes[second].frequency)
                    second = i;
            }

            nodes[first].active = false;
            nodes[second].active = false;
            nodes[count].frequency = nodes[first].frequency + nodes[second].frequency;
            nodes[count].left = first;
            nodes[count].right = second;
            nodes[count].active = true;
            count++;
            active--;
        }

        for (int i = 0; i < count; i++)
            if (nodes[i].active) return i;
        return -1;
    }

    static void createCodes(Node nodes[], int index, string prefix, string codes[])
    {
        if (nodes[index].symbol >= 0)
        {
            codes[nodes[index].symbol] = prefix.empty() ? "0" : prefix;
            return;
        }
        createCodes(nodes, nodes[index].left, prefix + "0", codes);
        createCodes(nodes, nodes[index].right, prefix + "1", codes);
    }

public:
    static bool compress(string inputPath, string outputPath)
    {
        if (inputPath.empty() || outputPath.empty() || inputPath == outputPath)
            return false;

        ifstream input(inputPath, ios::binary);
        if (!input) return false;

        uint64_t frequencies[256] = {};
        uint64_t originalSize = 0;
        char character;

        while (input.get(character))
        {
            frequencies[(unsigned char)character]++;
            originalSize++;
        }

        Node nodes[511];
        int count = 0;
        int root = buildTree(frequencies, nodes, count);

        string codes[256];
        if (root >= 0) createCodes(nodes, root, "", codes);

        input.clear();
        input.seekg(0);

        ofstream output(outputPath, ios::binary);
        if (!input || !output) return false;

        output.write("LLHF", 4);
        output.write((char*)&originalSize, sizeof(originalSize));
        output.write((char*)frequencies, sizeof(frequencies));

        unsigned char byte = 0;
        int bits = 0;

        while (input.get(character))
        {
            string code = codes[(unsigned char)character];
            for (char bit : code)
            {
                byte = (unsigned char)(byte << 1);
                if (bit == '1') byte |= 1;
                bits++;
                if (bits == 8)
                {
                    output.put((char)byte);
                    byte = 0;
                    bits = 0;
                }
            }
        }

        if (bits != 0) output.put((char)(byte << (8 - bits)));
        return (bool)output;
    }

    static bool decompress(string inputPath, string outputPath)
    {
        if (inputPath.empty() || outputPath.empty() || inputPath == outputPath)
            return false;

        ifstream input(inputPath, ios::binary);
        if (!input) return false;

        char magic[4];
        uint64_t originalSize = 0;
        uint64_t frequencies[256] = {};

        input.read(magic, 4);
        input.read((char*)&originalSize, sizeof(originalSize));
        input.read((char*)frequencies, sizeof(frequencies));

        if (!input || string(magic, 4) != "LLHF") return false;

        uint64_t total = 0;
        for (int i = 0; i < 256; i++)
        {
            if (UINT64_MAX - total < frequencies[i]) return false;
            total += frequencies[i];
        }
        if (total != originalSize) return false;

        Node nodes[511];
        int count = 0;
        int root = buildTree(frequencies, nodes, count);

        if (originalSize > 0 && root < 0) return false;

        ofstream output(outputPath, ios::binary);
        if (!output) return false;
        if (originalSize == 0) return true;

        if (nodes[root].symbol >= 0)
        {
            for (uint64_t i = 0; i < originalSize; i++)
                output.put((char)nodes[root].symbol);
            return (bool)output;
        }

        uint64_t decoded = 0;
        int current = root;
        char character;

        while (decoded < originalSize && input.get(character))
        {
            unsigned char byte = (unsigned char)character;
            for (int bit = 7; bit >= 0 && decoded < originalSize; bit--)
            {
                current = ((byte >> bit) & 1) ? nodes[current].right : nodes[current].left;
                if (current < 0 || current >= count) return false;
                if (nodes[current].symbol >= 0)
                {
                    output.put((char)nodes[current].symbol);
                    decoded++;
                    current = root;
                }
            }
        }
        return decoded == originalSize && (bool)output;
    }
};

class LifeLink
{
private:
    Database& database;
    DonorList donors;
    DonorBST bst;
    RequestStore requests;
    RequestQueue requestQueue;
    StatusStack statusHistory;
    NotificationQueue notifications;
    MatchList matches;
    Graph graph;
    int donationGap;
    int activeRequestID;

    bool saveDonor(Donor* donor)
    {
        sqlite3_stmt* statement = NULL;
        string query =
            "INSERT INTO Donors (donor_id, name, blood_group, location, contact, "
            "days_since_donation, available) VALUES (?, ?, ?, ?, ?, ?, ?);";
        if (!database.prepare(query, statement)) return false;

        sqlite3_bind_int(statement, 1, donor->id);
        bindText(statement, 2, donor->name);
        bindText(statement, 3, donor->bloodGroup);
        bindText(statement, 4, donor->location);
        bindText(statement, 5, donor->contact);
        sqlite3_bind_int(statement, 6, donor->daysSinceDonation);
        sqlite3_bind_int(statement, 7, donor->available);

        bool success = sqlite3_step(statement) == SQLITE_DONE;
        sqlite3_finalize(statement);
        return success;
    }

    bool saveRequest(Request* request)
    {
        sqlite3_stmt* statement = NULL;
        string query =
            "INSERT INTO BloodRequests (request_id, blood_group, hospital, location, "
            "urgency, units, status, selected_donor_id) VALUES (?, ?, ?, ?, ?, ?, ?, NULL);";
        if (!database.prepare(query, statement)) return false;

        sqlite3_bind_int(statement, 1, request->id);
        bindText(statement, 2, request->bloodGroup);
        bindText(statement, 3, request->hospital);
        bindText(statement, 4, request->location);
        bindText(statement, 5, request->urgency);
        sqlite3_bind_int(statement, 6, request->units);
        bindText(statement, 7, request->status);

        bool success = sqlite3_step(statement) == SQLITE_DONE;
        sqlite3_finalize(statement);
        return success;
    }

    bool saveStatus(Request* request)
    {
        sqlite3_stmt* statement = NULL;
        string query =
            "UPDATE BloodRequests SET status = ?, selected_donor_id = ? WHERE request_id = ?;";
        if (!database.prepare(query, statement)) return false;

        bindText(statement, 1, request->status);
        if (request->selectedDonorID == -1) sqlite3_bind_null(statement, 2);
        else sqlite3_bind_int(statement, 2, request->selectedDonorID);
        sqlite3_bind_int(statement, 3, request->id);

        bool success = sqlite3_step(statement) == SQLITE_DONE;
        sqlite3_finalize(statement);
        return success;
    }

    // stores the current match list so the website can verify "notify"
    void saveMatches(Request* request)
    {
        sqlite3_stmt* st = NULL;

        if (database.prepare("DELETE FROM DonorMatches WHERE request_id = ?;", st))
        {
            sqlite3_bind_int(st, 1, request->id);
            sqlite3_step(st);
            sqlite3_finalize(st);
        }

        for (MatchNode* t = matches.getHead(); t != NULL; t = t->next)
        {
            if (!database.prepare(
                "INSERT INTO DonorMatches (request_id, donor_id, distance_km, score) "
                "VALUES (?, ?, ?, ?);", st))
                continue;

            sqlite3_bind_int(st, 1, request->id);
            sqlite3_bind_int(st, 2, t->donor->id);
            sqlite3_bind_int(st, 3, t->distance);
            sqlite3_bind_int(st, 4, t->score);
            sqlite3_step(st);
            sqlite3_finalize(st);
        }
    }

    void loadData()
    {
        sqlite3_stmt* statement = NULL;

        string donorQuery =
            "SELECT donor_id, name, blood_group, location, contact, "
            "days_since_donation, available FROM Donors;";

        if (database.prepare(donorQuery, statement))
        {
            while (sqlite3_step(statement) == SQLITE_ROW)
            {
                Donor* donor = donors.addDonor(
                    sqlite3_column_int(statement, 0),
                    columnText(statement, 1), columnText(statement, 2),
                    columnText(statement, 3), columnText(statement, 4),
                    sqlite3_column_int(statement, 5));

                if (donor != NULL)
                    donor->available = sqlite3_column_int(statement, 6) != 0;
            }
            sqlite3_finalize(statement);
        }

        // shuffle donors before inserting into the BST so sorted IDs
        // do not turn the tree into a chain (expected height ~ log n)
        int donorCount = 0;
        for (Donor* d = donors.getHead(); d != NULL; d = d->next) donorCount++;

        if (donorCount > 0)
        {
            Donor** order = new Donor*[donorCount];
            int k = 0;
            for (Donor* d = donors.getHead(); d != NULL; d = d->next) order[k++] = d;

            srand((unsigned)time(NULL));
            for (int i = donorCount - 1; i > 0; i--)
            {
                int j = rand() % (i + 1);
                Donor* t = order[i];
                order[i] = order[j];
                order[j] = t;
            }
            for (int i = 0; i < donorCount; i++) bst.addDonor(order[i]);
            delete[] order;
        }

        string historyQuery =
            "SELECT donor_id, donation_date FROM DonationHistory ORDER BY donation_id;";

        if (database.prepare(historyQuery, statement))
        {
            while (sqlite3_step(statement) == SQLITE_ROW)
            {
                Donor* donor = donors.findDonor(sqlite3_column_int(statement, 0));
                if (donor != NULL)
                {
                    int oldDays = donor->daysSinceDonation;
                    bool oldHas = donor->hasDonated;
                    donor->addDonation(columnText(statement, 1));
                    donor->daysSinceDonation = oldDays;
                    donor->hasDonated = oldHas;
                }
            }
            sqlite3_finalize(statement);
        }

        // recompute days since the most recent recorded donation
        for (Donor* d = donors.getHead(); d != NULL; d = d->next)
        {
            int best = -1;
            for (DonationNode* n = d->donationHead; n != NULL; n = n->next)
            {
                int days = daysBetween(n->date);
                if (days >= 0 && (best < 0 || days < best)) best = days;
            }
            if (best >= 0)
            {
                d->daysSinceDonation = best;
                d->hasDonated = true;
            }
        }

        string requestQuery =
            "SELECT request_id, blood_group, location, hospital, urgency, units, "
            "status, selected_donor_id FROM BloodRequests;";

        if (database.prepare(requestQuery, statement))
        {
            while (sqlite3_step(statement) == SQLITE_ROW)
            {
                Request* request = requests.add(
                    sqlite3_column_int(statement, 0),
                    columnText(statement, 1), columnText(statement, 2),
                    columnText(statement, 3), columnText(statement, 4),
                    sqlite3_column_int(statement, 5));

                if (request == NULL) continue;

                request->status = columnText(statement, 6);
                if (sqlite3_column_type(statement, 7) != SQLITE_NULL)
                    request->selectedDonorID = sqlite3_column_int(statement, 7);

                if (request->status == "Pending") requestQueue.enqueue(request);
            }
            sqlite3_finalize(statement);
        }
    }

    bool changeStatus(Request* request, string newStatus, bool saveHistory = true)
    {
        if (request == NULL) return false;
        if (request->status == newStatus) return true;

        string previous = request->status;
        int previousDonor = request->selectedDonorID;

        if (request->queued) requestQueue.remove(request);

        request->status = newStatus;
        if (newStatus == "Pending" || newStatus == "Expired")
            request->selectedDonorID = -1;
        if (newStatus == "Pending") requestQueue.enqueue(request);

        if (!saveStatus(request))
        {
            if (request->queued) requestQueue.remove(request);
            request->status = previous;
            request->selectedDonorID = previousDonor;
            if (previous == "Pending") requestQueue.enqueue(request);
            return false;
        }

        if (saveHistory)
            statusHistory.push(request, previous, newStatus, previousDonor);
        return true;
    }

    int calculateScore(Donor* donor, Request* request, int distance)
    {
        int bloodPoints = donor->bloodGroup == request->bloodGroup ? 50 : 30;
        int donationPoints = donor->hasDonated ? donor->daysSinceDonation / 6 : 30;
        if (donationPoints > 30) donationPoints = 30;
        int distancePoints = 20 - distance;
        if (distancePoints < 0) distancePoints = 0;
        return bloodPoints + donationPoints + distancePoints;
    }

    void registerDonor()
    {
        int id, donated, days = -1;
        string name, bg, location, contact;

        if (!readNumber("Donor ID: ", id) || !readText("Name: ", name) ||
            !readText("Blood Group: ", bg) || !readText("Location: ", location) ||
            !readText("Contact: ", contact) ||
            !readNumber("Donated Before? 1.Yes 2.No: ", donated))
            return;

        bg = upper(bg);
        int locationIndex = graph.getIndex(location);

        if (name.empty() || contact.empty() || !validGroup(bg) ||
            locationIndex == -1 || (donated != 1 && donated != 2) ||
            donors.findDonor(id) != NULL)
        {
            cout << "Invalid donor details or duplicate ID.\n";
            return;
        }

        if (donated == 1 && !readNumber("Days Since Last Donation: ", days, true))
            return;

        Donor temporary(id, name, bg, graph.getLocation(locationIndex), contact, days);
        if (!saveDonor(&temporary)) { cout << "Failed to save donor.\n"; return; }

        Donor* donor = donors.addDonor(id, name, bg, graph.getLocation(locationIndex), contact, days);
        bst.addDonor(donor);
        cout << "Donor registered successfully!\n";
    }

    void createRequest()
    {
        int id, units, urgencyChoice;
        string bg, hospital, location;

        if (!readNumber("Request ID: ", id) ||
            !readText("Required Blood Group: ", bg) ||
            !readNumber("Units Required: ", units) ||
            !readText("Hospital: ", hospital) ||
            !readText("Location: ", location) ||
            !readNumber("Urgency 1.Critical 2.Urgent 3.Normal: ", urgencyChoice))
            return;

        bg = upper(bg);
        int locationIndex = graph.getIndex(location);

        if (!validGroup(bg) || hospital.empty() || locationIndex == -1 ||
            urgencyChoice < 1 || urgencyChoice > 3 || requests.find(id) != NULL)
        {
            cout << "Invalid request details.\n";
            return;
        }

        string levels[3] = {"Critical", "Urgent", "Normal"};
        Request temporary(id, bg, graph.getLocation(locationIndex), hospital,
                          levels[urgencyChoice - 1], units);
        if (!saveRequest(&temporary)) { cout << "Failed to save request.\n"; return; }

        Request* request = requests.add(id, bg, graph.getLocation(locationIndex),
                                        hospital, levels[urgencyChoice - 1], units);
        requestQueue.enqueue(request);
        cout << "Blood request created successfully!\n";
    }

    bool findMatches(Request* request)
    {
        matches.clear();
        activeRequestID = 0;

        int distances[Graph::MAX];
        int parent[Graph::MAX];

        if (!graph.dijkstra(request->location, distances, parent))
        {
            cout << "Invalid request location.\n";
            return false;
        }

        RankingBST ranking;

        for (int i = 0; i < 8; i++)
        {
            if (!compatible(GROUPS[i], request->bloodGroup)) continue;

            CandidateList candidates;
            bst.searchAllLocations(GROUPS[i], candidates);

            for (CandidateNode* temp = candidates.getHead(); temp != NULL; temp = temp->next)
            {
                Donor* donor = temp->donor;
                int index = graph.getIndex(donor->location);

                if (donor->available &&
                    (!donor->hasDonated || donor->daysSinceDonation >= donationGap) &&
                    index != -1 && distances[index] != Graph::INF)
                {
                    int distance = distances[index];
                    int score = calculateScore(donor, request, distance);
                    string route = graph.getPath(parent, index);
                    ranking.add(donor, score, distance,
                                donor->bloodGroup == request->bloodGroup, route);
                }
            }
        }

        ranking.writeResults(matches);

        if (matches.size() == 0)
        {
            cout << "No eligible compatible donors found.\n";
            return false;
        }

        if (!changeStatus(request, "In-Progress"))
        {
            cout << "Unable to update request status.\n";
            matches.clear();
            return false;
        }

        saveMatches(request);
        activeRequestID = request->id;

        cout << "\n===== MATCHING RESULTS =====\n";
        cout << "Request ID: " << request->id << endl;
        cout << "Blood Group: " << request->bloodGroup << endl;
        matches.display();

        for (MatchNode* temp = matches.getHead(); temp != NULL; temp = temp->next)
            notifications.enqueue(request->id, temp->donor->id);

        return true;
    }

    // tries every pending request once, so one request with no donors
    // cannot block the others (no starvation)
    void processRequest()
    {
        Request* skipped[1000];
        int skippedCount = 0;
        bool matched = false;
        Request* request;

        while (skippedCount < 1000 && (request = requestQueue.dequeue()) != NULL)
        {
            if (findMatches(request)) { matched = true; break; }
            skipped[skippedCount++] = request;
        }

        for (int i = 0; i < skippedCount; i++) requestQueue.enqueue(skipped[i]);

        if (!matched)
            cout << (skippedCount == 0 ? "No pending requests.\n"
                                       : "No pending request has eligible donors.\n");
    }

    void selectDonorForPickup()
    {
        if (activeRequestID == 0) { cout << "Run donor matching first.\n"; return; }

        Request* request = requests.find(activeRequestID);
        if (request == NULL || request->status != "In-Progress")
        {
            cout << "Request is not in progress.\n";
            return;
        }

        int donorID;
        if (!readNumber("Enter Donor ID: ", donorID)) return;

        for (MatchNode* temp = matches.getHead(); temp != NULL; temp = temp->next)
        {
            Donor* donor = temp->donor;
            if (donor->id != donorID) continue;

            if (!donor->available ||
                (donor->hasDonated && donor->daysSinceDonation < donationGap) ||
                !compatible(donor->bloodGroup, request->bloodGroup))
            {
                cout << "Donor is no longer eligible.\n";
                return;
            }

            int oldDonor = request->selectedDonorID;
            request->selectedDonorID = donorID;

            if (!saveStatus(request))
            {
                request->selectedDonorID = oldDonor;
                cout << "Failed to save donor selection.\n";
                return;
            }

            cout << "\n===== BLOOD PICKUP =====\n";
            cout << "Request ID: " << request->id;
            cout << "\nHospital: " << request->hospital;
            cout << "\nSelected Donor: " << donor->name;
            cout << "\nBlood Group: " << donor->bloodGroup;
            cout << "\nContact: " << donor->contact;
            cout << "\nDistance: " << temp->distance << " km";
            cout << "\nShortest Route: " << temp->route;
            cout << "\nSelection saved successfully!\n";
            cout << "Confirm consent and eligibility with the donor separately.\n";
            return;
        }
        cout << "Donor not found in matching results.\n";
    }

    void updateAvailability()
    {
        int id, choice;
        if (!readNumber("Donor ID: ", id) ||
            !readNumber("1.Available 2.Unavailable: ", choice))
            return;

        Donor* donor = donors.findDonor(id);
        if (donor == NULL || (choice != 1 && choice != 2))
        {
            cout << "Invalid donor or option.\n";
            return;
        }

        sqlite3_stmt* statement = NULL;
        if (!database.prepare("UPDATE Donors SET available = ? WHERE donor_id = ?;", statement))
            return;

        sqlite3_bind_int(statement, 1, choice == 1);
        sqlite3_bind_int(statement, 2, id);
        bool success = sqlite3_step(statement) == SQLITE_DONE;
        sqlite3_finalize(statement);

        if (!success) { cout << "Database update failed.\n"; return; }

        donor->available = choice == 1;

        if (!donor->available)
        {
            sqlite3_stmt* clearStatement = NULL;
            if (database.prepare(
                "UPDATE BloodRequests SET selected_donor_id = NULL WHERE selected_donor_id = ?;",
                clearStatement))
            {
                sqlite3_bind_int(clearStatement, 1, id);
                sqlite3_step(clearStatement);
                sqlite3_finalize(clearStatement);
            }
            requests.clearSelectedDonor(id);
        }
        cout << "Availability updated.\n";
    }

    void updateRequestStatus()
    {
        int id, choice;
        if (!readNumber("Request ID: ", id) ||
            !readNumber("1.Pending 2.In-Progress 3.Fulfilled 4.Expired: ", choice))
            return;

        Request* request = requests.find(id);
        if (request == NULL || choice < 1 || choice > 4)
        {
            cout << "Invalid request or status.\n";
            return;
        }

        string statuses[4] = {"Pending", "In-Progress", "Fulfilled", "Expired"};
        if (changeStatus(request, statuses[choice - 1]))
            cout << "Request status updated.\n";
        else
            cout << "Status update failed.\n";
    }

    void undoStatus()
    {
        Request* request = NULL;
        string previousStatus;
        int previousDonor = -1;

        if (!statusHistory.pop(request, previousStatus, previousDonor))
        {
            cout << "Nothing to undo.\n";
            return;
        }
        if (request == NULL) return;

        string currentStatus = request->status;
        int currentDonor = request->selectedDonorID;

        if (request->queued) requestQueue.remove(request);
        request->status = previousStatus;

        Donor* donor = donors.findDonor(previousDonor);
        if (donor != NULL && donor->available &&
            (!donor->hasDonated || donor->daysSinceDonation >= donationGap) &&
            compatible(donor->bloodGroup, request->bloodGroup))
            request->selectedDonorID = previousDonor;
        else
            request->selectedDonorID = -1;

        if (previousStatus == "Pending") requestQueue.enqueue(request);

        if (!saveStatus(request))
        {
            if (request->queued) requestQueue.remove(request);
            request->status = currentStatus;
            request->selectedDonorID = currentDonor;
            if (currentStatus == "Pending") requestQueue.enqueue(request);
            cout << "Undo failed.\n";
            return;
        }
        cout << "Status restored to " << previousStatus << endl;
    }

    void recordDonation()
    {
        int id;
        string date;

        if (!readNumber("Donor ID: ", id) ||
            !readText("Donation Date YYYY-MM-DD: ", date))
            return;

        Donor* donor = donors.findDonor(id);
        if (donor == NULL || !validDate(date) || daysBetween(date) < 0)
        {
            cout << "Invalid donor or donation date.\n";
            return;
        }

        if (!database.execute("BEGIN TRANSACTION;")) return;

        sqlite3_stmt* statement = NULL;
        bool success = database.prepare(
            "INSERT INTO DonationHistory (donor_id, donation_date) VALUES (?, ?);", statement);

        if (success)
        {
            sqlite3_bind_int(statement, 1, id);
            bindText(statement, 2, date);
            success = sqlite3_step(statement) == SQLITE_DONE;
            sqlite3_finalize(statement);
        }

        if (success)
            success = database.prepare(
                "UPDATE Donors SET days_since_donation = ? WHERE donor_id = ?;", statement);

        if (success)
        {
            sqlite3_bind_int(statement, 1, daysBetween(date));
            sqlite3_bind_int(statement, 2, id);
            success = sqlite3_step(statement) == SQLITE_DONE;
            sqlite3_finalize(statement);
        }

        if (!success)
        {
            database.execute("ROLLBACK;");
            cout << "Donation could not be saved.\n";
            return;
        }

        if (!database.execute("COMMIT;")) return;

        donor->addDonation(date);
        donor->daysSinceDonation = daysBetween(date);
        cout << "Donation recorded successfully.\n";
    }

public:
    LifeLink(Database& db) : database(db)
    {
        donationGap = 90;
        activeRequestID = 0;

        string locations[] = {"H-8", "I-8", "I-9", "I-10", "G-8", "G-9", "G-10",
                              "F-8", "F-9", "F-10", "Rawalpindi"};
        for (int i = 0; i < 11; i++) graph.addLocation(locations[i]);

        graph.addEdge("H-8", "I-8", 3);
        graph.addEdge("H-8", "G-8", 5);
        graph.addEdge("H-8", "I-9", 4);
        graph.addEdge("I-8", "I-9", 3);
        graph.addEdge("I-9", "I-10", 3);
        graph.addEdge("I-8", "Rawalpindi", 6);
        graph.addEdge("G-8", "G-9", 3);
        graph.addEdge("G-9", "G-10", 3);
        graph.addEdge("G-9", "I-9", 4);
        graph.addEdge("F-8", "F-9", 3);
        graph.addEdge("F-9", "F-10", 3);
        graph.addEdge("F-9", "G-9", 4);
        graph.addEdge("G-8", "F-8", 3);
        graph.addEdge("G-10", "I-10", 5);

        loadData();
    }

    // website mode: print ONLY json, then exit
    int matchJson(int id)
    {
        Request* request = requests.find(id);
        if (request == NULL)
        {
            cout << "{\"error\":\"Request not found\"}\n";
            return 2;
        }
        if (request->status != "Pending" && request->status != "In-Progress")
        {
            cout << "{\"error\":\"Request is not open\"}\n";
            return 2;
        }

        ostringstream hidden;
        streambuf* old = cout.rdbuf(hidden.rdbuf());
        bool ok = findMatches(request);
        cout.rdbuf(old);

        if (!ok)
        {
            cout << "{\"requestId\":" << id << ",\"matches\":[]}\n";
            return 0;
        }
        matches.exportJson(id);
        return 0;
    }

    void run()
    {
        int choice = 0;

        do
        {
            cout << "\n========== LifeLink ==========\n";
            cout << "1. Register Donor\n2. View Donors\n3. Create Blood Request\n";
            cout << "4. View Request Queue\n5. Match Next Request\n6. Next Results Page\n";
            cout << "7. Previous Results Page\n8. Remove Declined Donor\n";
            cout << "9. Update Donor Availability\n10. Change Request Status\n";
            cout << "11. Undo Status Change\n12. View All Requests\n";
            cout << "13. Send Next Notification\n14. Record Donation\n";
            cout << "15. View Donation History\n16. View Status History\n";
            cout << "17. Set Donation Gap\n18. Export Results as JSON\n";
            cout << "19. Compress Backup\n20. Restore Backup\n";
            cout << "21. View Graph\n22. Run Dijkstra\n";
            cout << "23. Select Donor for Blood Pickup\n24. Exit\n";

            if (!readNumber("Enter Choice: ", choice)) break;

            switch (choice)
            {
                case 1: registerDonor(); break;
                case 2: donors.displayDonors(); break;
                case 3: createRequest(); break;
                case 4: requestQueue.display(); break;
                case 5: processRequest(); break;
                case 6: matches.nextPage(); break;
                case 7: matches.previousPage(); break;
                case 8:
                {
                    int id;
                    if (readNumber("Declining Donor ID: ", id))
                        cout << (matches.remove(id) ? "Donor removed from results.\n"
                                                    : "Donor not found.\n");
                    break;
                }
                case 9: updateAvailability(); break;
                case 10: updateRequestStatus(); break;
                case 11: undoStatus(); break;
                case 12: requests.display(); break;
                case 13:
                    if (!notifications.sendNext()) cout << "No pending notifications.\n";
                    break;
                case 14: recordDonation(); break;
                case 15:
                {
                    int id;
                    if (readNumber("Donor ID: ", id)) donors.displayHistory(id);
                    break;
                }
                case 16: statusHistory.display(); break;
                case 17:
                {
                    int gap;
                    if (readNumber("Minimum Donation Gap: ", gap, true))
                    {
                        donationGap = gap;
                        cout << "Donation gap updated.\n";
                    }
                    break;
                }
                case 18:
                    if (activeRequestID == 0) cout << "Run matching first.\n";
                    else matches.exportJson(activeRequestID);
                    break;
                case 19:
                case 20:
                {
                    string inputPath, outputPath;
                    if (!readText("Input File: ", inputPath) ||
                        !readText("Output File: ", outputPath))
                        break;

                    if (outputPath == "../database/lifelink.db" ||
                        outputPath == "database/lifelink.db")
                    {
                        cout << "Cannot overwrite active database.\n";
                        break;
                    }

                    bool success = choice == 19 ? Huffman::compress(inputPath, outputPath)
                                                : Huffman::decompress(inputPath, outputPath);
                    cout << (success ? "Backup operation successful.\n"
                                     : "Backup operation failed.\n");
                    break;
                }
                case 21: graph.displayGraph(); break;
                case 22:
                {
                    string source;
                    if (readText("Source Location: ", source)) graph.displayDistances(source);
                    break;
                }
                case 23: selectDonorForPickup(); break;
                case 24: cout << "Thank you for using LifeLink!\n"; break;
                default: cout << "Invalid Choice.\n";
            }
        } while (choice != 24);
    }
};

int main(int argc, char** argv)
{
    string dbPath = "../database/lifelink.db";
    int matchId = 0;

    for (int i = 1; i < argc; i++)
    {
        string arg = argv[i];
        if (arg == "--db" && i + 1 < argc) dbPath = argv[++i];
        else if (arg == "--match" && i + 1 < argc) matchId = atoi(argv[++i]);
    }

    Database database;
    if (!database.connect(dbPath, matchId > 0)) return 1;
    LifeLink app(database);
    if (matchId > 0) return app.matchJson(matchId);
    app.run();
    return 0;
}
