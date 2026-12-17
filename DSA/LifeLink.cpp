#include <iostream>
#include <string>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <cstdint>

using namespace std;

const int BLOOD_GROUP_COUNT = 8;
const int PAGE_SIZE = 3;
const string BLOOD_GROUPS[BLOOD_GROUP_COUNT] = {
    "O-", "O+", "A-", "A+", "B-", "B+", "AB-", "AB+"
};

int bloodGroupIndex(const string& group)
{
    for(int i = 0; i < BLOOD_GROUP_COUNT; ++i)
        if(BLOOD_GROUPS[i] == group)
            return i;
    return -1;
}

bool validBloodGroup(const string& group)
{
    return bloodGroupIndex(group) != -1;
}

bool readPositiveInt(const string& prompt, int& value, bool allowZero = false)
{
    string input;
    while(true)
    {
        cout << prompt;
        if(!getline(cin, input))
            return false;

        int number = 0;
        bool valid = !input.empty();
        for(size_t i = 0; i < input.length(); ++i)
        {
            if(input[i] < '0' || input[i] > '9' ||
               number > (1000000 - (input[i] - '0')) / 10)
            {
                valid = false;
                break;
            }
            number = number * 10 + (input[i] - '0');
        }

        if(valid && ((allowZero && number >= 0) ||
                     (!allowZero && number > 0)))
        {
            value = number;
            return true;
        }
        cout << "Enter a valid " << (allowZero ? "non-negative" : "positive")
             << " number.\n";
    }
}

bool readLine(const string& prompt, string& value)
{
    cout << prompt;
    if(!getline(cin, value))
        return false;
    return true;
}

string escapeJson(const string& value)
{
    string escaped;
    for(size_t i = 0; i < value.length(); ++i)
    {
        unsigned char character = static_cast<unsigned char>(value[i]);
        if(character == '"' || character == '\\')
        {
            escaped += '\\';
            escaped += static_cast<char>(character);
        }
        else if(character == '\n')
            escaped += "\\n";
        else if(character == '\r')
            escaped += "\\r";
        else if(character == '\t')
            escaped += "\\t";
        else if(character < 0x20)
            escaped += ' ';
        else
            escaped += static_cast<char>(character);
    }
    return escaped;
}

struct DonationNode
{
    string date;
    DonationNode* previous;
    DonationNode* next;

    DonationNode(const string& donationDate)
        : date(donationDate), previous(NULL), next(NULL) {}
};

struct Donor
{
    int id;
    string name;
    string bloodGroup;
    string district;
    string contact;
    int daysSinceDonation;
    bool hasDonated;
    bool available;
    DonationNode* donationsHead;
    DonationNode* donationsTail;
    Donor* next;

    Donor(int donorId, const string& donorName, const string& group,
          const string& donorDistrict, const string& donorContact, int days)
        : id(donorId), name(donorName), bloodGroup(group),
          district(donorDistrict), contact(donorContact),
          daysSinceDonation(days), hasDonated(days >= 0), available(true), donationsHead(NULL),
          donationsTail(NULL), next(NULL) {}

    ~Donor()
    {
        while(donationsHead != NULL)
        {
            DonationNode* current = donationsHead;
            donationsHead = donationsHead->next;
            delete current;
        }
    }

    void addDonation(const string& date)
    {
        DonationNode* entry = new DonationNode(date);
        entry->previous = donationsTail;
        if(donationsTail != NULL)
            donationsTail->next = entry;
        else
            donationsHead = entry;
        donationsTail = entry;
        daysSinceDonation = 0;
        hasDonated = true;
    }
};

class DonorStore
{
private:
    Donor* head;
    Donor* tail;

public:
    DonorStore() : head(NULL), tail(NULL) {}

    ~DonorStore()
    {
        while(head != NULL)
        {
            Donor* current = head;
            head = head->next;
            delete current;
        }
    }

    Donor* find(int id) const
    {
        for(Donor* current = head; current != NULL; current = current->next)
            if(current->id == id)
                return current;
        return NULL;
    }

    bool add(int id, const string& name, const string& group,
             const string& district, const string& contact, int days)
    {
        if(find(id) != NULL)
            return false;
        Donor* donor = new Donor(id, name, group, district, contact, days);
        if(tail != NULL)
            tail->next = donor;
        else
            head = donor;
        tail = donor;
        return true;
    }

    Donor* getHead() const { return head; }

    int count() const
    {
        int total = 0;
        for(Donor* current = head; current != NULL; current = current->next)
            ++total;
        return total;
    }

    void display() const
    {
        if(head == NULL)
        {
            cout << "\nNo donors registered.\n";
            return;
        }

        cout << "\n===== REGISTERED DONORS =====\n";
        for(Donor* donor = head; donor != NULL; donor = donor->next)
        {
            cout << "ID: " << donor->id
                 << " | Name: " << donor->name
                 << " | Group: " << donor->bloodGroup
                 << " | District: " << donor->district
                 << " | Available: " << (donor->available ? "Yes" : "No")
                 << " | Days since donation: "
                 << (donor->hasDonated ? donor->daysSinceDonation : -1)
                 << '\n';
        }
    }

    void displayDonationHistory(int id) const
    {
        Donor* donor = find(id);
        if(donor == NULL)
        {
            cout << "Donor not found.\n";
            return;
        }
        if(donor->donationsHead == NULL)
        {
            cout << "No donation history recorded.\n";
            return;
        }

        cout << "\nDonation history for " << donor->name << " (oldest first):\n";
        for(DonationNode* item = donor->donationsHead;
            item != NULL; item = item->next)
            cout << "  " << item->date << '\n';

        cout << "Newest first:\n";
        for(DonationNode* item = donor->donationsTail;
            item != NULL; item = item->previous)
            cout << "  " << item->date << '\n';
    }
};

class CompatibilityTable
{
private:
    bool canDonate[BLOOD_GROUP_COUNT][BLOOD_GROUP_COUNT];

public:
    CompatibilityTable()
    {
        for(int recipient = 0; recipient < BLOOD_GROUP_COUNT; ++recipient)
            for(int donor = 0; donor < BLOOD_GROUP_COUNT; ++donor)
                canDonate[recipient][donor] = false;

        const int compatible[][4] = {
            {0, -1, -1, -1}, // O-
            {0, 1, -1, -1},  // O+
            {0, 2, -1, -1},  // A-
            {0, 1, 2, 3},    // A+
            {0, 4, -1, -1},  // B-
            {0, 1, 4, 5},    // B+
            {0, 2, 4, 6},    // AB-
            {0, 1, 2, 3}     // AB+; remaining groups added below
        };

        for(int recipient = 0; recipient < BLOOD_GROUP_COUNT; ++recipient)
            for(int i = 0; i < 4 && compatible[recipient][i] != -1; ++i)
                canDonate[recipient][compatible[recipient][i]] = true;

        canDonate[7][4] = true;
        canDonate[7][5] = true;
        canDonate[7][6] = true;
        canDonate[7][7] = true;
    }

    bool isCompatible(const string& donorGroup, const string& recipientGroup) const
    {
        int donor = bloodGroupIndex(donorGroup);
        int recipient = bloodGroupIndex(recipientGroup);
        return donor != -1 && recipient != -1 && canDonate[recipient][donor];
    }

    int compatibleGroups(const string& recipientGroup, string output[]) const
    {
        int recipient = bloodGroupIndex(recipientGroup);
        if(recipient == -1)
            return 0;
        int count = 0;
        for(int donor = 0; donor < BLOOD_GROUP_COUNT; ++donor)
            if(canDonate[recipient][donor])
                output[count++] = BLOOD_GROUPS[donor];
        return count;
    }
};

struct CandidateNode
{
    Donor* donor;
    CandidateNode* next;
    explicit CandidateNode(Donor* value) : donor(value), next(NULL) {}
};

class CandidateList
{
private:
    CandidateNode* head;
    CandidateNode* tail;

public:
    CandidateList() : head(NULL), tail(NULL) {}
    ~CandidateList() { clear(); }

    void append(Donor* donor)
    {
        CandidateNode* node = new CandidateNode(donor);
        if(tail != NULL)
            tail->next = node;
        else
            head = node;
        tail = node;
    }

    CandidateNode* getHead() const { return head; }

    void clear()
    {
        while(head != NULL)
        {
            CandidateNode* current = head;
            head = head->next;
            delete current;
        }
        tail = NULL;
    }
};

int compareDonorKey(const Donor* donor, const string& group,
                    const string& district)
{
    if(donor->bloodGroup < group) return -1;
    if(donor->bloodGroup > group) return 1;
    if(donor->district < district) return -1;
    if(donor->district > district) return 1;
    return 0;
}

struct DonorTreeNode
{
    Donor* donor;
    DonorTreeNode* left;
    DonorTreeNode* right;
    explicit DonorTreeNode(Donor* value)
        : donor(value), left(NULL), right(NULL) {}
};

class DonorIndex
{
private:
    DonorTreeNode* root;

    static bool lessKey(const Donor* a, const Donor* b)
    {
        if(a->bloodGroup != b->bloodGroup)
            return a->bloodGroup < b->bloodGroup;
        if(a->district != b->district)
            return a->district < b->district;
        return a->id < b->id;
    }

    static DonorTreeNode* insert(DonorTreeNode* node, Donor* donor)
    {
        if(node == NULL)
            return new DonorTreeNode(donor);
        if(lessKey(donor, node->donor))
            node->left = insert(node->left, donor);
        else
            node->right = insert(node->right, donor);
        return node;
    }

    static void collectRange(DonorTreeNode* node, const string& group,
                             const string& district, CandidateList& output)
    {
        if(node == NULL)
            return;
        int comparison = compareDonorKey(node->donor, group, district);
        if(comparison >= 0)
            collectRange(node->left, group, district, output);
        if(comparison == 0)
            output.append(node->donor);
        if(comparison <= 0)
            collectRange(node->right, group, district, output);
    }

    static void clear(DonorTreeNode* node)
    {
        if(node == NULL)
            return;
        clear(node->left);
        clear(node->right);
        delete node;
    }

public:
    DonorIndex() : root(NULL) {}
    ~DonorIndex() { clear(root); }

    void buildShuffled(const DonorStore& donors)
    {
        clear(root);
        root = NULL;

        int total = donors.count();
        if(total == 0)
            return;

        Donor** shuffled = new Donor*[total];
        int index = 0;
        for(Donor* donor = donors.getHead(); donor != NULL; donor = donor->next)
            shuffled[index++] = donor;

        for(int i = total - 1; i > 0; --i)
        {
            int j = rand() % (i + 1);
            Donor* temporary = shuffled[i];
            shuffled[i] = shuffled[j];
            shuffled[j] = temporary;
        }

        for(int i = 0; i < total; ++i)
            root = insert(root, shuffled[i]);
        delete[] shuffled;
    }

    void findGroupAndDistrict(const string& group, const string& district,
                              CandidateList& output) const
    {
        collectRange(root, group, district, output);
    }
};

struct RankedTreeNode
{
    Donor* donor;
    int score;
    bool exactMatch;
    RankedTreeNode* left;
    RankedTreeNode* right;
    RankedTreeNode(Donor* value, int donorScore, bool exact)
        : donor(value), score(donorScore), exactMatch(exact),
          left(NULL), right(NULL) {}
};

struct MatchNode
{
    Donor* donor;
    int score;
    bool exactMatch;
    MatchNode* previous;
    MatchNode* next;
    MatchNode(Donor* value, int donorScore, bool exact)
        : donor(value), score(donorScore), exactMatch(exact),
          previous(NULL), next(NULL) {}
};

class MatchList
{
private:
    MatchNode* head;
    MatchNode* tail;
    MatchNode* pageStart;
    int pageNumber;
    int count;

    void resetPaging()
    {
        pageStart = head;
        pageNumber = 0;
    }

public:
    MatchList() : head(NULL), tail(NULL), pageStart(NULL),
                  pageNumber(0), count(0) {}
    ~MatchList() { clear(); }

    void clear()
    {
        while(head != NULL)
        {
            MatchNode* current = head;
            head = head->next;
            delete current;
        }
        tail = pageStart = NULL;
        pageNumber = count = 0;
    }

    void append(Donor* donor, int score, bool exactMatch)
    {
        MatchNode* node = new MatchNode(donor, score, exactMatch);
        node->previous = tail;
        if(tail != NULL)
            tail->next = node;
        else
            head = node;
        tail = node;
        ++count;
        if(count == 1)
            resetPaging();
    }

    int size() const { return count; }
    MatchNode* getHead() const { return head; }
    bool containsDonor(int donorId) const
    {
        for(MatchNode* item = head; item != NULL; item = item->next)
            if(item->donor->id == donorId)
                return true;
        return false;
    }

    void displayPage() const
    {
        if(pageStart == NULL)
        {
            cout << "\nNo eligible matching donors.\n";
            return;
        }

        cout << "\n===== MATCHES (page " << pageNumber + 1 << ") =====\n";
        MatchNode* current = pageStart;
        for(int i = 0; i < PAGE_SIZE && current != NULL; ++i)
        {
            cout << "ID: " << current->donor->id
                 << " | Name: " << current->donor->name
                 << " | Group: " << current->donor->bloodGroup
                 << " | District: " << current->donor->district
                 << " | Score: " << current->score
                 << " | Match: "
                 << (current->exactMatch ? "exact group" : "compatible group")
                 << " | Days since donation: "
                 << (current->donor->hasDonated
                     ? current->donor->daysSinceDonation : -1)
                 << '\n';
            current = current->next;
        }
        cout << "Total matches: " << count << '\n';
    }

    void writeJson(int requestId) const
    {
        cout << "{\"requestId\":" << requestId << ",\"matches\":[";
        MatchNode* current = head;
        bool first = true;
        while(current != NULL)
        {
            if(!first)
                cout << ',';
            first = false;
            cout << "{\"id\":" << current->donor->id
                 << ",\"name\":\"" << escapeJson(current->donor->name)
                 << "\",\"bloodGroup\":\""
                 << escapeJson(current->donor->bloodGroup)
                 << "\",\"district\":\""
                 << escapeJson(current->donor->district)
                 << "\",\"score\":" << current->score
                 << ",\"daysSinceDonation\":";
            if(current->donor->hasDonated)
                cout << current->donor->daysSinceDonation;
            else
                cout << "null";
            cout << ",\"reason\":\""
                 << (current->exactMatch ? "exact group match"
                                         : "compatible blood group")
                 << "\"}";
            current = current->next;
        }
        cout << "]}\n";
    }

    void nextPage()
    {
        if(pageStart == NULL)
        {
            cout << "There are no match pages.\n";
            return;
        }
        MatchNode* nextStart = pageStart;
        for(int i = 0; i < PAGE_SIZE && nextStart != NULL; ++i)
            nextStart = nextStart->next;
        if(nextStart == NULL)
        {
            cout << "Already on the last page.\n";
            return;
        }
        pageStart = nextStart;
        ++pageNumber;
        displayPage();
    }

    void previousPage()
    {
        if(pageStart == NULL || pageNumber == 0)
        {
            cout << "Already on the first page.\n";
            return;
        }
        MatchNode* previousStart = pageStart;
        for(int i = 0; i < PAGE_SIZE && previousStart != NULL; ++i)
            previousStart = previousStart->previous;
        pageStart = previousStart == NULL ? head : previousStart;
        --pageNumber;
        displayPage();
    }

    bool removeDonor(int donorId)
    {
        MatchNode* current = head;
        while(current != NULL && current->donor->id != donorId)
            current = current->next;
        if(current == NULL)
            return false;

        if(current->previous != NULL)
            current->previous->next = current->next;
        else
            head = current->next;
        if(current->next != NULL)
            current->next->previous = current->previous;
        else
            tail = current->previous;
        delete current;
        --count;
        resetPaging();
        return true;
    }
};

class RankingTree
{
private:
    RankedTreeNode* root;
    MatchList& output;
    string requestedGroup;

    static RankedTreeNode* insert(RankedTreeNode* node, Donor* donor, int score,
                                  bool exactMatch)
    {
        if(node == NULL)
            return new RankedTreeNode(donor, score, exactMatch);
        if(score < node->score ||
           (score == node->score && donor->id < node->donor->id))
            node->left = insert(node->left, donor, score, exactMatch);
        else
            node->right = insert(node->right, donor, score, exactMatch);
        return node;
    }

    void reverseInOrder(RankedTreeNode* node)
    {
        if(node == NULL)
            return;
        reverseInOrder(node->right);
        output.append(node->donor, node->score, node->exactMatch);
        reverseInOrder(node->left);
    }

    static void clear(RankedTreeNode* node)
    {
        if(node == NULL)
            return;
        clear(node->left);
        clear(node->right);
        delete node;
    }

public:
    RankingTree(MatchList& matches, const string& group)
        : root(NULL), output(matches), requestedGroup(group) {}
    ~RankingTree() { clear(root); }

    void add(Donor* donor, int score)
    {
        root = insert(root, donor, score,
                      donor->bloodGroup == requestedGroup);
    }

    void writeRankedResults()
    {
        reverseInOrder(root);
    }
};

struct ResponseNode;

struct Request
{
    int id;
    string bloodGroup;
    int units;
    string urgency;
    string hospital;
    string district;
    string status;
    bool queued;
    ResponseNode* responses;
    Request* next;
    Request* queueNext;

    Request(int requestId, const string& group, int requestedUnits,
            const string& requestUrgency, const string& requestHospital,
            const string& requestDistrict)
        : id(requestId), bloodGroup(group), units(requestedUnits),
          urgency(requestUrgency), hospital(requestHospital),
          district(requestDistrict), status("Pending"), queued(false),
          responses(NULL), next(NULL), queueNext(NULL) {}

    ~Request();

    void recordResponse(int donorId, const string& response);
};

struct ResponseNode
{
    int donorId;
    string response;
    ResponseNode* next;
    ResponseNode(int id, const string& value)
        : donorId(id), response(value), next(NULL) {}
};

Request::~Request()
{
    while(responses != NULL)
    {
        ResponseNode* current = responses;
        responses = responses->next;
        delete current;
    }
}

void Request::recordResponse(int donorId, const string& response)
{
    for(ResponseNode* item = responses; item != NULL; item = item->next)
    {
        if(item->donorId == donorId)
        {
            item->response = response;
            return;
        }
    }
    ResponseNode* item = new ResponseNode(donorId, response);
    item->next = responses;
    responses = item;
}

class RequestQueues
{
private:
    Request* fronts[3];
    Request* rears[3];

    int urgencyIndex(const string& urgency) const
    {
        if(urgency == "Critical") return 0;
        if(urgency == "Urgent") return 1;
        return 2;
    }

    void enqueueAt(Request* request, int index)
    {
        request->queueNext = NULL;
        if(rears[index] != NULL)
            rears[index]->queueNext = request;
        else
            fronts[index] = request;
        rears[index] = request;
        request->queued = true;
    }

public:
    RequestQueues()
    {
        for(int i = 0; i < 3; ++i)
            fronts[i] = rears[i] = NULL;
    }

    void enqueue(Request* request)
    {
        if(request != NULL && !request->queued)
            enqueueAt(request, urgencyIndex(request->urgency));
    }

    bool remove(Request* request)
    {
        if(request == NULL || !request->queued)
            return false;
        int index = urgencyIndex(request->urgency);
        Request* previous = NULL;
        Request* current = fronts[index];
        while(current != NULL && current != request)
        {
            previous = current;
            current = current->queueNext;
        }
        if(current == NULL)
            return false;
        if(previous != NULL)
            previous->queueNext = current->queueNext;
        else
            fronts[index] = current->queueNext;
        if(rears[index] == current)
            rears[index] = previous;
        current->queueNext = NULL;
        current->queued = false;
        return true;
    }

    Request* dequeue()
    {
        for(int i = 0; i < 3; ++i)
        {
            if(fronts[i] != NULL)
            {
                Request* request = fronts[i];
                fronts[i] = request->queueNext;
                if(fronts[i] == NULL)
                    rears[i] = NULL;
                request->queueNext = NULL;
                request->queued = false;
                return request;
            }
        }
        return NULL;
    }

    void display() const
    {
        bool any = false;
        const char* labels[3] = {"Critical", "Urgent", "Normal"};
        cout << "\n===== REQUEST QUEUES =====\n";
        for(int i = 0; i < 3; ++i)
        {
            for(Request* request = fronts[i]; request != NULL;
                request = request->queueNext)
            {
                any = true;
                cout << labels[i] << " | Request " << request->id
                     << " | " << request->bloodGroup << " | "
                     << request->district << " | " << request->status << '\n';
            }
        }
        if(!any)
            cout << "No pending requests.\n";
    }
};

class RequestStore
{
private:
    Request* head;
    Request* tail;

public:
    RequestStore() : head(NULL), tail(NULL) {}

    ~RequestStore()
    {
        while(head != NULL)
        {
            Request* current = head;
            head = head->next;
            delete current;
        }
    }

    Request* find(int id) const
    {
        for(Request* request = head; request != NULL; request = request->next)
            if(request->id == id)
                return request;
        return NULL;
    }

    Request* add(int id, const string& group, int units,
                 const string& urgency, const string& hospital,
                 const string& district)
    {
        if(find(id) != NULL)
            return NULL;
        Request* request = new Request(id, group, units, urgency,
                                       hospital, district);
        if(tail != NULL)
            tail->next = request;
        else
            head = request;
        tail = request;
        return request;
    }

    void display() const
    {
        if(head == NULL)
        {
            cout << "\nNo requests have been created.\n";
            return;
        }
        cout << "\n===== REQUEST HISTORY =====\n";
        for(Request* request = head; request != NULL; request = request->next)
        {
            cout << "ID: " << request->id
                 << " | Group: " << request->bloodGroup
                 << " | Units: " << request->units
                 << " | Urgency: " << request->urgency
                 << " | District: " << request->district
                 << " | Status: " << request->status << '\n';
            for(ResponseNode* response = request->responses;
                response != NULL; response = response->next)
                cout << "  Donor " << response->donorId
                     << " response: " << response->response << '\n';
        }
    }
};

struct StatusChange
{
    Request* request;
    string previousStatus;
    string newStatus;
    StatusChange* next;
    StatusChange(Request* value, const string& oldValue, const string& newValue)
        : request(value), previousStatus(oldValue), newStatus(newValue), next(NULL) {}
};

class StatusHistory
{
private:
    StatusChange* top;

public:
    StatusHistory() : top(NULL) {}
    ~StatusHistory()
    {
        while(top != NULL)
        {
            StatusChange* current = top;
            top = top->next;
            delete current;
        }
    }

    void push(Request* request, const string& oldStatus, const string& newStatus)
    {
        StatusChange* change = new StatusChange(request, oldStatus, newStatus);
        change->next = top;
        top = change;
    }

    bool pop(StatusChange& result)
    {
        if(top == NULL)
            return false;
        StatusChange* current = top;
        result.request = current->request;
        result.previousStatus = current->previousStatus;
        result.newStatus = current->newStatus;
        top = top->next;
        delete current;
        return true;
    }

    void display() const
    {
        if(top == NULL)
        {
            cout << "No status changes recorded.\n";
            return;
        }
        cout << "\n===== STATUS HISTORY (latest first) =====\n";
        for(StatusChange* item = top; item != NULL; item = item->next)
            cout << "Request " << item->request->id << ": "
                 << item->previousStatus << " -> " << item->newStatus << '\n';
    }
};

struct Notification
{
    int requestId;
    int donorId;
    Notification* next;
    Notification(int request, int donor)
        : requestId(request), donorId(donor), next(NULL) {}
};

class NotificationQueue
{
private:
    Notification* front;
    Notification* rear;

public:
    NotificationQueue() : front(NULL), rear(NULL) {}
    ~NotificationQueue()
    {
        while(front != NULL)
        {
            Notification* current = front;
            front = front->next;
            delete current;
        }
    }

    void enqueue(int requestId, int donorId)
    {
        Notification* notification = new Notification(requestId, donorId);
        if(rear != NULL)
            rear->next = notification;
        else
            front = notification;
        rear = notification;
    }

    bool sendNext()
    {
        if(front == NULL)
            return false;
        Notification* notification = front;
        front = front->next;
        if(front == NULL)
            rear = NULL;
        cout << "Notification sent to donor " << notification->donorId
             << " for request " << notification->requestId << ".\n";
        delete notification;
        return true;
    }

    void remove(int requestId, int donorId)
    {
        Notification* previous = NULL;
        Notification* current = front;
        while(current != NULL)
        {
            if(current->requestId == requestId && current->donorId == donorId)
            {
                if(previous != NULL)
                    previous->next = current->next;
                else
                    front = current->next;
                if(rear == current)
                    rear = previous;
                delete current;
                return;
            }
            previous = current;
            current = current->next;
        }
    }
};

struct HuffmanNode
{
    uint64_t frequency;
    int symbol;
    int left;
    int right;
    bool active;
};

class HuffmanBackup
{
private:
    static int buildTree(const uint64_t frequencies[256],
                         HuffmanNode nodes[511], int& nodeCount)
    {
        nodeCount = 0;
        int activeCount = 0;
        for(int i = 0; i < 256; ++i)
        {
            if(frequencies[i] == 0)
                continue;
            nodes[nodeCount].frequency = frequencies[i];
            nodes[nodeCount].symbol = i;
            nodes[nodeCount].left = -1;
            nodes[nodeCount].right = -1;
            nodes[nodeCount].active = true;
            ++nodeCount;
            ++activeCount;
        }

        while(activeCount > 1)
        {
            int first = -1;
            int second = -1;
            for(int i = 0; i < nodeCount; ++i)
            {
                if(!nodes[i].active)
                    continue;
                if(first == -1 || nodes[i].frequency < nodes[first].frequency)
                {
                    second = first;
                    first = i;
                }
                else if(second == -1 ||
                        nodes[i].frequency < nodes[second].frequency)
                    second = i;
            }

            if(first == -1 || second == -1 || nodeCount >= 511)
                return -1;
            nodes[first].active = false;
            nodes[second].active = false;
            nodes[nodeCount].frequency =
                nodes[first].frequency + nodes[second].frequency;
            nodes[nodeCount].symbol = -1;
            nodes[nodeCount].left = first;
            nodes[nodeCount].right = second;
            nodes[nodeCount].active = true;
            ++nodeCount;
            --activeCount;
        }

        for(int i = 0; i < nodeCount; ++i)
            if(nodes[i].active)
                return i;
        return -1;
    }

    static void createCodes(const HuffmanNode nodes[511], int node,
                            char path[256], int depth,
                            char codes[256][256], int& codeLengths[256])
    {
        if(node == -1)
            return;
        if(nodes[node].symbol != -1)
        {
            if(depth == 0)
            {
                path[0] = '0';
                depth = 1;
            }
            path[depth] = '\0';
            int symbol = nodes[node].symbol;
            codeLengths[symbol] = depth;
            for(int i = 0; i < depth; ++i)
                codes[symbol][i] = path[i];
            codes[symbol][depth] = '\0';
            return;
        }

        path[depth] = '0';
        createCodes(nodes, nodes[node].left, path, depth + 1,
                    codes, codeLengths);
        path[depth] = '1';
        createCodes(nodes, nodes[node].right, path, depth + 1,
                    codes, codeLengths);
    }

public:
    static bool compress(const string& inputPath, const string& outputPath)
    {
        if(inputPath == outputPath)
        {
            cout << "Input and output paths must be different.\n";
            return false;
        }

        uint64_t frequencies[256] = {};
        uint64_t originalSize = 0;
        ifstream input(inputPath.c_str(), ios::binary);
        if(!input)
        {
            cout << "Could not open the backup input file.\n";
            return false;
        }

        char character;
        while(input.get(character))
        {
            ++frequencies[static_cast<unsigned char>(character)];
            ++originalSize;
        }
        if(input.bad())
        {
            cout << "Failed while reading the backup input file.\n";
            return false;
        }
        input.close();

        HuffmanNode nodes[511];
        int nodeCount = 0;
        int root = buildTree(frequencies, nodes, nodeCount);
        if(originalSize != 0 && root == -1)
        {
            cout << "Could not build the Huffman code tree.\n";
            return false;
        }

        char codes[256][256] = {};
        int codeLengths[256] = {};
        char path[256] = {};
        if(root != -1)
            createCodes(nodes, root, path, 0, codes, codeLengths);

        ifstream source(inputPath.c_str(), ios::binary);
        ofstream output(outputPath.c_str(), ios::binary);
        if(!source || !output)
        {
            cout << "Could not open the compression input or output file.\n";
            return false;
        }

        const char magic[4] = {'L', 'L', 'H', 'F'};
        output.write(magic, sizeof(magic));
        output.write(reinterpret_cast<const char*>(&originalSize),
                     sizeof(originalSize));
        output.write(reinterpret_cast<const char*>(frequencies),
                     sizeof(frequencies));

        unsigned char byte = 0;
        int bitCount = 0;
        uint64_t encodedBits = 0;
        while(source.get(character))
        {
            unsigned char symbol = static_cast<unsigned char>(character);
            for(int i = 0; i < codeLengths[symbol]; ++i)
            {
                byte = static_cast<unsigned char>(byte << 1);
                if(codes[symbol][i] == '1')
                    byte = static_cast<unsigned char>(byte | 1);
                ++bitCount;
                ++encodedBits;
                if(bitCount == 8)
                {
                    output.put(static_cast<char>(byte));
                    byte = 0;
                    bitCount = 0;
                }
            }
        }
        if(bitCount != 0)
        {
            byte = static_cast<unsigned char>(byte << (8 - bitCount));
            output.put(static_cast<char>(byte));
        }
        if(source.bad() || !output)
        {
            cout << "Failed while writing the compressed backup.\n";
            return false;
        }

        uint64_t compressedBytes = 4 + sizeof(originalSize) +
            sizeof(frequencies) + (encodedBits + 7) / 8;
        cout << "Backup compressed. Original bytes: " << originalSize
             << ", estimated compressed bytes: " << compressedBytes;
        if(originalSize != 0)
            cout << ", ratio: "
                 << (100.0 * compressedBytes / originalSize) << "%";
        cout << ".\n";
        return true;
    }

    static bool decompress(const string& inputPath, const string& outputPath)
    {
        if(inputPath == outputPath)
        {
            cout << "Input and output paths must be different.\n";
            return false;
        }
        ifstream input(inputPath.c_str(), ios::binary);
        if(!input)
        {
            cout << "Could not open the compressed backup.\n";
            return false;
        }

        char magic[4];
        uint64_t originalSize = 0;
        uint64_t frequencies[256] = {};
        input.read(magic, sizeof(magic));
        input.read(reinterpret_cast<char*>(&originalSize), sizeof(originalSize));
        input.read(reinterpret_cast<char*>(frequencies), sizeof(frequencies));
        if(!input || magic[0] != 'L' || magic[1] != 'L' ||
           magic[2] != 'H' || magic[3] != 'F')
        {
            cout << "Invalid or incomplete Huffman backup file.\n";
            return false;
        }

        uint64_t frequencyTotal = 0;
        for(int i = 0; i < 256; ++i)
            frequencyTotal += frequencies[i];
        if(frequencyTotal != originalSize)
        {
            cout << "Backup metadata is inconsistent.\n";
            return false;
        }

        HuffmanNode nodes[511];
        int nodeCount = 0;
        int root = buildTree(frequencies, nodes, nodeCount);
        if(originalSize != 0 && root == -1)
        {
            cout << "Could not rebuild the Huffman code tree.\n";
            return false;
        }
        ofstream output(outputPath.c_str(), ios::binary);
        if(!output)
        {
            cout << "Could not open the restored backup output file.\n";
            return false;
        }
        if(originalSize == 0)
        {
            cout << "Empty backup restored.\n";
            return true;
        }
        if(nodes[root].symbol != -1)
        {
            for(uint64_t i = 0; i < originalSize; ++i)
                output.put(static_cast<char>(nodes[root].symbol));
            if(!output)
            {
                cout << "Failed while restoring the backup.\n";
                return false;
            }
            cout << "Backup restored exactly (" << originalSize << " bytes).\n";
            return true;
        }

        uint64_t decoded = 0;
        int current = root;
        char encoded;
        while(decoded < originalSize && input.get(encoded))
        {
            unsigned char byte = static_cast<unsigned char>(encoded);
            for(int bit = 7; bit >= 0 && decoded < originalSize; --bit)
            {
                current = ((byte >> bit) & 1)
                    ? nodes[current].right : nodes[current].left;
                if(current < 0 || current >= nodeCount)
                {
                    cout << "Compressed backup contains an invalid code.\n";
                    return false;
                }
                if(nodes[current].symbol != -1)
                {
                    output.put(static_cast<char>(nodes[current].symbol));
                    ++decoded;
                    current = root;
                }
            }
        }
        if(decoded != originalSize || !output)
        {
            cout << "Compressed backup ended before it could be restored.\n";
            return false;
        }
        cout << "Backup restored exactly (" << originalSize << " bytes).\n";
        return true;
    }
};

class LifeLink
{
private:
    DonorStore donors;
    RequestStore requests;
    RequestQueues requestQueues;
    CompatibilityTable compatibility;
    MatchList matches;
    NotificationQueue notifications;
    StatusHistory statusHistory;
    int minimumDonationGap;
    int activeRequestId;

    void changeStatus(Request* request, const string& newStatus,
                      bool recordHistory)
    {
        if(request == NULL || request->status == newStatus)
            return;
        string oldStatus = request->status;
        if(oldStatus == "Pending")
            requestQueues.remove(request);
        request->status = newStatus;
        if(newStatus == "Pending")
            requestQueues.enqueue(request);
        if(recordHistory)
            statusHistory.push(request, oldStatus, newStatus);
    }

    int donorScore(const Donor* donor, const Request* request) const
    {
        int base = donor->bloodGroup == request->bloodGroup ? 50 : 30;
        int donationPoints = donor->hasDonated
            ? donor->daysSinceDonation / 6 : 30;
        if(donationPoints > 30)
            donationPoints = 30;
        return base + donationPoints;
    }

    bool runMatching(Request* request)
    {
        matches.clear();
        if(request == NULL)
            return false;

        DonorIndex index;
        index.buildShuffled(donors);
        string groups[BLOOD_GROUP_COUNT];
        int groupCount = compatibility.compatibleGroups(
            request->bloodGroup, groups
        );
        CandidateList candidates;

        for(int i = 0; i < groupCount; ++i)
            index.findGroupAndDistrict(groups[i], request->district, candidates);

        RankingTree ranking(matches, request->bloodGroup);
        int eligibleCount = 0;
        for(CandidateNode* item = candidates.getHead();
            item != NULL; item = item->next)
        {
            Donor* donor = item->donor;
            if(!donor->available ||
               (donor->hasDonated &&
                donor->daysSinceDonation < minimumDonationGap))
                continue;
            ranking.add(donor, donorScore(donor, request));
            ++eligibleCount;
        }

        ranking.writeRankedResults();
        cout << "\nRequest " << request->id << " | " << request->urgency
             << " | " << request->bloodGroup << " | "
             << request->district << " | " << request->units << " unit(s)\n";
        if(eligibleCount == 0)
        {
            cout << "No eligible compatible donors found; request remains queued.\n";
            requestQueues.enqueue(request);
            return false;
        }

        activeRequestId = request->id;
        changeStatus(request, "In-Progress", true);
        matches.displayPage();
        for(MatchNode* item = matches.getHead();
            item != NULL; item = item->next)
            notifications.enqueue(request->id, item->donor->id);
        return true;
    }

    void createDonor()
    {
        int id, hasDonated, days = -1;
        string name, group, district, contact;
        if(!readPositiveInt("Donor ID: ", id) ||
           !readLine("Name: ", name) ||
           !readLine("Blood group (O-, O+, A-, A+, B-, B+, AB-, AB+): ", group) ||
           !readLine("District: ", district) ||
           !readLine("Contact number: ", contact) ||
           !readPositiveInt("Has donated before? 1. Yes  2. No: ", hasDonated))
            return;

        if(name.empty() || district.empty() || contact.empty() ||
           !validBloodGroup(group) || (hasDonated != 1 && hasDonated != 2))
        {
            cout << "Invalid donor details. Donor was not registered.\n";
            return;
        }
        if(hasDonated == 1 &&
           !readPositiveInt("Days since last donation: ", days, true))
            return;
        if(!donors.add(id, name, group, district, contact, days))
        {
            cout << "That donor ID already exists.\n";
            return;
        }
        cout << "Donor registered.\n";
    }

    void createRequest()
    {
        int id, units, urgencyChoice;
        string group, hospital, district;
        if(!readPositiveInt("Request ID: ", id) ||
           !readLine("Required blood group: ", group) ||
           !readPositiveInt("Units required: ", units) ||
           !readLine("Hospital: ", hospital) ||
           !readLine("District: ", district))
            return;
        if(!validBloodGroup(group) || hospital.empty() || district.empty())
        {
            cout << "Invalid request details. Request was not created.\n";
            return;
        }
        cout << "Urgency: 1. Critical  2. Urgent  3. Normal\n";
        if(!readPositiveInt("Choose urgency: ", urgencyChoice))
            return;
        if(urgencyChoice < 1 || urgencyChoice > 3)
        {
            cout << "Invalid urgency level.\n";
            return;
        }
        const char* levels[] = {"Critical", "Urgent", "Normal"};
        Request* request = requests.add(id, group, units,
                                        levels[urgencyChoice - 1],
                                        hospital, district);
        if(request == NULL)
        {
            cout << "That request ID already exists.\n";
            return;
        }
        requestQueues.enqueue(request);
        cout << "Request created and added to the "
             << request->urgency << " queue.\n";
    }

    void processNextRequest()
    {
        Request* request = requestQueues.dequeue();
        if(request == NULL)
        {
            cout << "There are no pending requests.\n";
            return;
        }
        runMatching(request);
    }

    void updateAvailability()
    {
        int id, choice;
        if(!readPositiveInt("Donor ID: ", id))
            return;
        Donor* donor = donors.find(id);
        if(donor == NULL)
        {
            cout << "Donor not found.\n";
            return;
        }
        cout << "1. Available  2. Unavailable\n";
        if(!readPositiveInt("Choose status: ", choice))
            return;
        if(choice != 1 && choice != 2)
        {
            cout << "Invalid availability option.\n";
            return;
        }
        donor->available = choice == 1;
        cout << "Availability updated.\n";
    }

    void changeRequestStatus()
    {
        int id, choice;
        if(!readPositiveInt("Request ID: ", id))
            return;
        Request* request = requests.find(id);
        if(request == NULL)
        {
            cout << "Request not found.\n";
            return;
        }
        cout << "1. Pending  2. In-Progress  3. Fulfilled  4. Expired\n";
        if(!readPositiveInt("New status: ", choice))
            return;
        const char* statuses[] = {
            "Pending", "In-Progress", "Fulfilled", "Expired"
        };
        if(choice < 1 || choice > 4)
        {
            cout << "Invalid status.\n";
            return;
        }
        changeStatus(request, statuses[choice - 1], true);
        cout << "Request status updated to " << request->status << ".\n";
    }

    void undoStatusChange()
    {
        StatusChange change(NULL, "", "");
        if(!statusHistory.pop(change))
        {
            cout << "There is no status change to undo.\n";
            return;
        }
        changeStatus(change.request, change.previousStatus, false);
        cout << "Request " << change.request->id << " restored to "
             << change.previousStatus << ".\n";
    }

    void recordDonation()
    {
        int id;
        string date;
        if(!readPositiveInt("Donor ID: ", id) ||
           !readLine("Donation date (for example 2026-12-17): ", date))
            return;
        Donor* donor = donors.find(id);
        if(donor == NULL || date.empty())
        {
            cout << "Donor not found or date is empty.\n";
            return;
        }
        donor->addDonation(date);
        cout << "Donation recorded. Eligibility gap starts from zero days.\n";
    }

    void recordDonorResponse()
    {
        int requestId, donorId, choice;
        if(!readPositiveInt("Request ID: ", requestId) ||
           !readPositiveInt("Donor ID: ", donorId))
            return;

        Request* request = requests.find(requestId);
        if(request == NULL || requestId != activeRequestId ||
           !matches.containsDonor(donorId))
        {
            cout << "That donor is not in the current request's match list.\n";
            return;
        }
        cout << "1. Accept  2. Decline\n";
        if(!readPositiveInt("Donor response: ", choice))
            return;
        if(choice != 1 && choice != 2)
        {
            cout << "Invalid response.\n";
            return;
        }

        if(choice == 1)
        {
            request->recordResponse(donorId, "Accepted");
            notifications.remove(requestId, donorId);
            cout << "Donor acceptance recorded.\n";
            return;
        }

        request->recordResponse(donorId, "Declined");
        notifications.remove(requestId, donorId);
        matches.removeDonor(donorId);
        cout << "Donor decline recorded and donor removed from results.\n";
        if(matches.size() == 0)
            changeStatus(request, "Pending", true);
    }

    void showMatchPage()
    {
        if(activeRequestId == 0)
        {
            cout << "Run a match before paging results.\n";
            return;
        }
        matches.displayPage();
    }

public:
    LifeLink() : minimumDonationGap(90), activeRequestId(0) {}

    void run()
    {
        srand(static_cast<unsigned int>(time(NULL)));
        int choice = 0;
        do
        {
            cout << "\n========== LifeLink ==========\n"
                 << "1. Register donor\n"
                 << "2. View donors\n"
                 << "3. Create blood request\n"
                 << "4. View urgency queues\n"
                 << "5. Match next request\n"
                 << "6. Next results page\n"
                 << "7. Previous results page\n"
                 << "8. Remove donor who declined\n"
                 << "9. Update donor availability\n"
                 << "10. Change request status\n"
                 << "11. Undo last status change\n"
                 << "12. View requests\n"
                 << "13. Send next notification\n"
                 << "14. Record donation\n"
                 << "15. View donor donation history\n"
                 << "16. View status history\n"
                 << "17. Change minimum donation gap\n"
                 << "18. Export current matches as JSON\n"
                 << "19. Compress backup with Huffman coding\n"
                 << "20. Restore Huffman backup\n"
                 << "21. Record donor response\n"
                 << "22. Exit\n";
            if(!readPositiveInt("Choose: ", choice))
                break;

            switch(choice)
            {
                case 1: createDonor(); break;
                case 2: donors.display(); break;
                case 3: createRequest(); break;
                case 4: requestQueues.display(); break;
                case 5: processNextRequest(); break;
                case 6: matches.nextPage(); break;
                case 7: matches.previousPage(); break;
                case 8:
                {
                    int id;
                    if(readPositiveInt("Declining donor ID: ", id))
                    {
                        if(matches.removeDonor(id))
                            cout << "Donor removed from the current result list.\n";
                        else
                            cout << "Donor is not in the current result list.\n";
                    }
                    break;
                }
                case 9: updateAvailability(); break;
                case 10: changeRequestStatus(); break;
                case 11: undoStatusChange(); break;
                case 12: requests.display(); break;
                case 13:
                    if(!notifications.sendNext())
                        cout << "No notifications are waiting.\n";
                    break;
                case 14: recordDonation(); break;
                case 15:
                {
                    int id;
                    if(readPositiveInt("Donor ID: ", id))
                        donors.displayDonationHistory(id);
                    break;
                }
                case 16: statusHistory.display(); break;
                case 17:
                {
                    int gap;
                    if(readPositiveInt("Minimum donation gap in days: ", gap))
                    {
                        minimumDonationGap = gap;
                        cout << "Minimum gap set to " << minimumDonationGap
                             << " days.\n";
                    }
                    break;
                }
                case 18:
                    if(activeRequestId == 0)
                        cout << "Run a match before exporting results.\n";
                    else
                        matches.writeJson(activeRequestId);
                    break;
                case 19:
                case 20:
                {
                    string inputPath, outputPath;
                    if(!readLine("Input file path: ", inputPath) ||
                       !readLine("Output file path: ", outputPath))
                        break;
                    if(choice == 19)
                        HuffmanBackup::compress(inputPath, outputPath);
                    else
                        HuffmanBackup::decompress(inputPath, outputPath);
                    break;
                }
                case 21: recordDonorResponse(); break;
                case 22: cout << "Thank you for using LifeLink.\n"; break;
                default: cout << "Choose a number from 1 to 22.\n";
            }
        } while(choice != 22);
    }
};

int main()
{
    LifeLink application;
    application.run();
    return 0;
}
