#include <windows.h>
#include <iostream>
#include <string>
#include <vector>
using namespace std;
const string MAILBOX_DIR = "Mailboxes";
struct Message
{
    DWORD size;
    string body;
};
struct Mailbox
{
    DWORD maxSize;
    DWORD messageCount;
    DWORD totalSize;
    DWORD crc;
    vector<Message> messages;
};
DWORD CalculateCRC(const vector<Message>& messages)
{
    DWORD crc = 0;
    for (const Message& msg : messages)
    {
        for (char c : msg.body)
        {
            crc += (unsigned char)c;
            crc = crc * 31;
        }
    }
    return crc;
}
void CreateMailboxDirectory()
{
    CreateDirectoryA(MAILBOX_DIR.c_str(), NULL);
}
bool SaveMailbox(const string& fileName, Mailbox& mailbox)
{
    mailbox.messageCount = mailbox.messages.size();
    mailbox.totalSize = 0;
    for (const Message& msg : mailbox.messages)
    {
        mailbox.totalSize += msg.size;
    }
    mailbox.crc = CalculateCRC(mailbox.messages);
    DWORD fileSize =
        sizeof(DWORD) * 4 +
        mailbox.totalSize +
        mailbox.messageCount * sizeof(DWORD);
    HANDLE hFile =
        CreateFileA(
            fileName.c_str(),
            GENERIC_READ | GENERIC_WRITE,
            0,
            NULL,
            CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            NULL
        );
    if (hFile == INVALID_HANDLE_VALUE)
        return false;
    HANDLE hMapping =
        CreateFileMappingA(
            hFile,
            NULL,
            PAGE_READWRITE,
            0,
            fileSize,
            NULL
        );
    if (hMapping == NULL)
    {
        CloseHandle(hFile);
        return false;
    }
    BYTE* data =
        (BYTE*)MapViewOfFile(
            hMapping,
            FILE_MAP_ALL_ACCESS,
            0,
            0,
            fileSize
        );
    if (data == NULL)
    {
        CloseHandle(hMapping);
        CloseHandle(hFile);
        return false;
    }
    BYTE* ptr = data;
    memcpy(ptr, &mailbox.maxSize, sizeof(DWORD));
    ptr += sizeof(DWORD);
    memcpy(ptr, &mailbox.messageCount, sizeof(DWORD));
    ptr += sizeof(DWORD);
    memcpy(ptr, &mailbox.totalSize, sizeof(DWORD));
    ptr += sizeof(DWORD);
    memcpy(ptr, &mailbox.crc, sizeof(DWORD));
    ptr += sizeof(DWORD);
    for (const Message& msg : mailbox.messages)
    {
        memcpy(ptr, &msg.size, sizeof(DWORD));
        ptr += sizeof(DWORD);
        memcpy(ptr, msg.body.c_str(), msg.size);
        ptr += msg.size;
    }
    UnmapViewOfFile(data);
    CloseHandle(hMapping);
    CloseHandle(hFile);
    return true;
}
bool LoadMailbox(const string& fileName, Mailbox& mailbox)
{
    HANDLE hFile =
        CreateFileA(
            fileName.c_str(),
            GENERIC_READ,
            FILE_SHARE_READ,
            NULL,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            NULL
        );
    if (hFile == INVALID_HANDLE_VALUE)
        return false;
    DWORD fileSize = GetFileSize(hFile, NULL);
    if (fileSize == INVALID_FILE_SIZE || fileSize == 0)
    {
        CloseHandle(hFile);
        return false;
    }
    HANDLE hMapping =
        CreateFileMappingA(
            hFile,
            NULL,
            PAGE_READONLY,
            0,
            0,
            NULL
        );
    if (hMapping == NULL)
    {
        CloseHandle(hFile);
        return false;
    }
    BYTE* data =
        (BYTE*)MapViewOfFile(
            hMapping,
            FILE_MAP_READ,
            0,
            0,
            0
        );
    if (data == NULL)
    {
        CloseHandle(hMapping);
        CloseHandle(hFile);
        return false;
    }
    BYTE* ptr = data;
    memcpy(&mailbox.maxSize, ptr, sizeof(DWORD));
    ptr += sizeof(DWORD);
    memcpy(&mailbox.messageCount, ptr, sizeof(DWORD));
    ptr += sizeof(DWORD);
    memcpy(&mailbox.totalSize, ptr, sizeof(DWORD));
    ptr += sizeof(DWORD);
    memcpy(&mailbox.crc, ptr, sizeof(DWORD));
    ptr += sizeof(DWORD);
    mailbox.messages.clear();
    for (DWORD i = 0; i < mailbox.messageCount; i++)
    {
        Message msg;
        memcpy(&msg.size, ptr, sizeof(DWORD));
        ptr += sizeof(DWORD);
        msg.body.assign((char*)ptr, msg.size);
        ptr += msg.size;
        mailbox.messages.push_back(msg);
    }
    DWORD calculatedCrc = CalculateCRC(mailbox.messages);
    if (calculatedCrc != mailbox.crc)
    {
        cout << "Помилка: контрольна сума не збігається." << endl;
    }
    UnmapViewOfFile(data);
    CloseHandle(hMapping);
    CloseHandle(hFile);
    return true;
}
void CreateMailbox()
{
    CreateMailboxDirectory();
    string name;
    DWORD maxSize;
    cout << "Введіть назву поштової скриньки: ";
    cin >> name;
    cout << "Введіть максимальний розмір скриньки у байтах: ";
    cin >> maxSize;
    Mailbox mailbox;
    mailbox.maxSize = maxSize;
    mailbox.messageCount = 0;
    mailbox.totalSize = 0;
    mailbox.crc = 0;
    string fileName = MAILBOX_DIR + "/" + name + ".mbx";
    if (SaveMailbox(fileName, mailbox))
    {
        cout << "Поштову скриньку створено.\n";
    }
}
void AddMessage()
{
    string name;
    string text;
    cout << "Введіть назву поштової скриньки: ";
    cin >> name;
    cin.ignore();
    cout << "Введіть текст повідомлення: ";
    getline(cin, text);
    string fileName = MAILBOX_DIR + "/" + name + ".mbx";
    Mailbox mailbox;
    if (!LoadMailbox(fileName, mailbox))
    {
        return;
    }
    DWORD messageSize = text.size();
    if (mailbox.totalSize + messageSize > mailbox.maxSize)
    {
        cout << "Недостатньо місця у поштовій скриньці.\n";
        return;
    }
    Message msg;
    msg.size = messageSize;
    msg.body = text;
    mailbox.messages.push_back(msg);
    SaveMailbox(fileName, mailbox);
    cout << "Повідомлення додано.\n";
}
void ReadMessage(bool deleteAfterRead)
{
    string name;
    int index;
    cout << "Введіть назву поштової скриньки: ";
    cin >> name;
    string fileName = MAILBOX_DIR + "/" + name + ".mbx";
    Mailbox mailbox;
    if (!LoadMailbox(fileName, mailbox))
    {
        return;
    }
    if (mailbox.messages.empty())
    {
        cout << "Скринька порожня.\n";
        return;
    }
    cout << "Введіть номер повідомлення: ";
    cin >> index;
    if (index < 1 || index > mailbox.messages.size())
    {
        cout << "Неправильний номер повідомлення.\n";
        return;
    }
    cout << "Повідомлення: " << mailbox.messages[index - 1].body << endl;
    if (deleteAfterRead)
    {
        mailbox.messages.erase(mailbox.messages.begin() + index - 1);
        SaveMailbox(fileName, mailbox);
        cout << "Повідомлення прочитано і видалено.\n";
    }
}
void DeleteMessage()
{
    string name;
    int index;
    cout << "Введіть назву поштової скриньки: ";
    cin >> name;
    string fileName = MAILBOX_DIR + "/" + name + ".mbx";
    Mailbox mailbox;
    if (!LoadMailbox(fileName, mailbox))
    {
        return;
    }
    cout << "Введіть номер повідомлення для видалення: ";
    cin >> index;
    if (index < 1 || index > mailbox.messages.size())
    {
        cout << "Неправильний номер повідомлення.\n";
        return;
    }
    mailbox.messages.erase(mailbox.messages.begin() + index - 1);
    SaveMailbox(fileName, mailbox);
    cout << "Повідомлення видалено.\n";
}

void DeleteAllMessages()
{
    string name;
    cout << "Введіть назву поштової скриньки: ";
    cin >> name;
    string fileName = MAILBOX_DIR + "/" + name + ".mbx";
    Mailbox mailbox;
    if (!LoadMailbox(fileName, mailbox))
    {
        return;
    }
    mailbox.messages.clear();
    SaveMailbox(fileName, mailbox);
    cout << "Усі повідомлення видалено.\n";
}
void GetMessageCount()
{
    string name;
    cout << "Введіть назву поштової скриньки: ";
    cin >> name;
    string fileName = MAILBOX_DIR + "/" + name + ".mbx";
    Mailbox mailbox;
    if (!LoadMailbox(fileName, mailbox))
    {
        return;
    }
    cout << "Кількість повідомлень: " << mailbox.messages.size() << endl;
}
void GetMailboxCount()
{
    string searchPath = MAILBOX_DIR + "/*.mbx";
    WIN32_FIND_DATAA findData;
    HANDLE hFind = FindFirstFileA(searchPath.c_str(), &findData);
    if (hFind == INVALID_HANDLE_VALUE)
    {
        cout << "Поштових скриньок немає.\n";
        return;
    }
    int count = 0;
    do
    {
        count++;
    } while (FindNextFileA(hFind, &findData));
    FindClose(hFind);
    cout << "Загальна кількість поштових скриньок: " << count << endl;
}
void CheckIntegrity()
{
    string name;
    cout << "Введіть назву поштової скриньки: ";
    cin >> name;
    string fileName = MAILBOX_DIR + "/" + name + ".mbx";
    Mailbox mailbox;
    if (!LoadMailbox(fileName, mailbox))
    {
        return;
    }
    DWORD currentCRC = CalculateCRC(mailbox.messages);
    if (currentCRC == mailbox.crc)
    {
        cout << "Цілісність поштової скриньки не порушена.\n";
    }
    else
    {
        cout << "Увага! Цілісність поштової скриньки порушена.\n";
    }
}
int main()
{
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);
    CreateMailboxDirectory();
    int choice;
    do
    {
        cout << "\n===== МЕНЮ =====\n";
        cout << "1. Створити поштову скриньку\n";
        cout << "2. Додати повідомлення\n";
        cout << "3. Прочитати повідомлення без видалення\n";
        cout << "4. Прочитати повідомлення з видаленням\n";
        cout << "5. Видалити задане повідомлення\n";
        cout << "6. Видалити всі повідомлення\n";
        cout << "7. Визначити кількість повідомлень\n";
        cout << "8. Визначити кількість поштових скриньок\n";
        cout << "9. Перевірити цілісність скриньки\n";
        cout << "0. Вихід\n";
        cout << "Ваш вибір: ";
        cin >> choice;
        switch (choice)
        {
        case 1:
            CreateMailbox();
            break;
        case 2:
            AddMessage();
            break;
        case 3:
            ReadMessage(false);
            break;
        case 4:
            ReadMessage(true);
            break;
        case 5:
            DeleteMessage();
            break;
        case 6:
            DeleteAllMessages();
            break;
        case 7:
            GetMessageCount();
            break;
        case 8:
            GetMailboxCount();
            break;
        case 9:
            CheckIntegrity();
            break;
        case 0:
            cout << "Завершення програми.\n";
            break;
        default:
            cout << "Неправильний вибір.\n";
        }
    } while (choice != 0);
    return 0;
}