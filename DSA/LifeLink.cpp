#include <iostream>
#include <string>
using namespace std;

class Donor
{
public:
    int donorID;
    string name;
    string bloodGroup;
    string location;
    Donor* next;

    Donor(int id, string n, string bg, string loc)
    {
        donorID = id;
        name = n;
        bloodGroup = bg;
        location = loc;
        next = NULL;
    }
};

class DonorList
{
private:
    Donor* head;

public:
    DonorList()
    {
        head = NULL;
    }

    void addDonor(int id, string name, string bloodGroup, string location)
    {
        Donor* newDonor = new Donor(id, name, bloodGroup, location);

        if(head == NULL)
        {
            head = newDonor;
            return;
        }

        Donor* temp = head;

        while(temp->next != NULL)
        {
            temp = temp->next;
        }

        temp->next = newDonor;
    }

    void displayDonors()
    {
        if(head == NULL)
        {
            cout << "\nNo donors registered.\n";
            return;
        }

        Donor* temp = head;

        while(temp != NULL)
        {
            cout << "\nID: " << temp->donorID;
            cout << "\nName: " << temp->name;
            cout << "\nBlood Group: " << temp->bloodGroup;
            cout << "\nLocation: " << temp->location;
            cout << "\n---------------------\n";

            temp = temp->next;
        }
    }
};

class HistoryNode
{
public:
    string action;
    HistoryNode* next;

    HistoryNode(string a)
    {
        action = a;
        next = NULL;
    }
};

class HistoryStack
{
private:
    HistoryNode* top;

public:
    HistoryStack()
    {
        top = NULL;
    }

    void push(string action)
    {
        HistoryNode* newNode = new HistoryNode(action);

        newNode->next = top;
        top = newNode;
    }

    void displayHistory()
    {
        if(top == NULL)
        {
            cout << "\nNo History Available.\n";
            return;
        }

        cout << "\n===== HISTORY =====\n";

        HistoryNode* temp = top;

        while(temp != NULL)
        {
            cout << temp->action << endl;
            temp = temp->next;
        }
    }
};

class RequestNode
{
public:
    int requestID;
    string bloodGroup;
    RequestNode* next;

    RequestNode(int id, string bg)
    {
        requestID = id;
        bloodGroup = bg;
        next = NULL;
    }
};

class RequestQueue
{
private:
    RequestNode* front;
    RequestNode* rear;

public:
    RequestQueue()
    {
        front = rear = NULL;
    }

    void enqueue(int id, string bg)
    {
        RequestNode* newNode = new RequestNode(id, bg);

        if(front == NULL)
        {
            front = rear = newNode;
            return;
        }

        rear->next = newNode;
        rear = newNode;
    }

    void displayRequests()
    {
        if(front == NULL)
        {
            cout << "\nNo Blood Requests Available.\n";
            return;
        }

        RequestNode* temp = front;

        cout << "\n===== BLOOD REQUESTS =====\n";

        while(temp != NULL)
        {
            cout << "\nRequest ID: "
                 << temp->requestID;

            cout << "\nBlood Group: "
                 << temp->bloodGroup;

            cout << "\n-------------------\n";

            temp = temp->next;
        }
    }
};
class BSTNode
{
public:
    string bloodGroup;
    BSTNode* left;
    BSTNode* right;

    BSTNode(string bg)
    {
        bloodGroup = bg;
        left = NULL;
        right = NULL;
    }
};

class BloodGroupBST
{
private:
    BSTNode* root;

    BSTNode* insert(BSTNode* node, string bloodGroup)
    {
        if(node == NULL)
            return new BSTNode(bloodGroup);

        if(bloodGroup < node->bloodGroup)
            node->left = insert(node->left, bloodGroup);

        else if(bloodGroup > node->bloodGroup)
            node->right = insert(node->right, bloodGroup);

        return node;
    }

    bool search(BSTNode* node, string bloodGroup)
    {
        if(node == NULL)
            return false;

        if(node->bloodGroup == bloodGroup)
            return true;

        if(bloodGroup < node->bloodGroup)
            return search(node->left, bloodGroup);

        return search(node->right, bloodGroup);
    }

public:
    BloodGroupBST()
    {
        root = NULL;
    }

    void insertBloodGroup(string bloodGroup)
    {
        root = insert(root, bloodGroup);
    }

    bool searchBloodGroup(string bloodGroup)
    {
        return search(root, bloodGroup);
    }
};
int main()
{
    DonorList donors;
    HistoryStack history;
    RequestQueue requests;
   BloodGroupBST bst;
    int choice;
    do
    {
        cout << "\n===== LifeLink =====\n";
        cout << "1. Register Donor\n";
        cout << "2. View Donors\n";
        cout << "3. Create Blood Request\n";
        cout << "4. View History\n";
        cout << "5. View Blood Requests\n";
        cout << "6. Search Blood Group\n";
        cout << "7. Exit\n";
        cout << "Enter Choice: ";
        cin >> choice;
        switch(choice)
        {
            case 1:
            {
                int id;
                string name;
                string bloodGroup;
                string location;

                cout << "\nEnter Donor ID: ";
                cin >> id;

                cin.ignore();

                cout << "Enter Name: ";
                getline(cin, name);

                cout << "Enter Blood Group: ";
                getline(cin, bloodGroup);

                cout << "Enter Location: ";
                getline(cin, location);

                donors.addDonor(id, name, bloodGroup, location);
                bst.insertBloodGroup(bloodGroup);
                history.push("Donor Registered: " + name);

                cout << "\nDonor Registered Successfully!\n";
                break;
            }

            case 2:
                donors.displayDonors();
                break;

            case 3:
            {
                int requestID;
                string bloodGroup;

                cout << "\nEnter Request ID: ";
                cin >> requestID;

                cin.ignore();

                cout << "Enter Required Blood Group: ";
                getline(cin, bloodGroup);

                requests.enqueue(requestID, bloodGroup);

                history.push("Blood Request Created");

                cout << "\nBlood Request Added Successfully!\n";
                break;
            }

            case 4:
                history.displayHistory();
                break;

            case 5:
                requests.displayRequests();
                break;
 case 6:
{
    string searchGroup;

    cin.ignore();

    cout << "\nEnter Blood Group to Search: ";
    getline(cin, searchGroup);

    if(bst.searchBloodGroup(searchGroup))
    {
        cout << "\nBlood Group Found!\n";
    }
    else
    {
        cout << "\nBlood Group Not Found!\n";
    }
    break;
}
           case 7:
    cout << "\nThank you for using LifeLink.\n";
    break;
               
        }
    } while(choice != 7);

    return 0;
}