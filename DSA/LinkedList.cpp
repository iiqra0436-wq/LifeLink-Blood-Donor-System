#include <iostream>
using namespace std;
#include <string>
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
        Donor* temp = head;

        while(temp != NULL)
        {
            cout << "\nDonor ID: " << temp->donorID;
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

    donors.addDonor(1, "Ali", "A+", "I-8");
    donors.addDonor(2, "Ahmed", "O+", "G-8");
    donors.addDonor(3, "Sana", "B+", "F-10");

    cout << "Registered Donors:\n";
    donors.displayDonors();

    return 0;
}