#include <iostream>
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

int main()
{
    DonorList donors;
    int choice;

    do
    {
        cout << "\n===== LifeLink =====\n";
        cout << "1. Register Donor\n";
        cout << "2. View Donors\n";
        cout << "3. Exit\n";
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

                cout << "Enter Name: ";
                cin >> name;

                cout << "Enter Blood Group: ";
                cin >> bloodGroup;

                cout << "Enter Location: ";
                cin >> location;

                donors.addDonor(id, name, bloodGroup, location);

                cout << "\nDonor Registered Successfully!\n";
                break;
            }

            case 2:
                donors.displayDonors();
                break;

            case 3:
                cout << "\nThank you for using LifeLink.\n";
                break;

            default:
                cout << "\nInvalid Choice!\n";
        }

    } while(choice != 3);

    return 0;
}