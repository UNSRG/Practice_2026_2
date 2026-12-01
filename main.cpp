#include <iostream>
#include <vector>
#include <string>
#include <cmath>
#include <iomanip>
#include <limits>
#include <cctype>
#include <fstream>
#include <sstream>
#include <algorithm>

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

using namespace std;

enum class OperationType {
    Charge,
    Payment
};

struct Transaction {
    OperationType type;
    string date;
    double amount;
    string comment;

    Transaction(OperationType type_,
                const string& date_,
                double amount_,
                const string& comment_)
        : type(type_),
          date(date_),
          amount(amount_),
          comment(comment_) {}

    string getTypeAsString() const {
        return (type == OperationType::Charge) ? "Начисление" : "Оплата";
    }

    string getTypeCode() const {
        return (type == OperationType::Charge) ? "CHARGE" : "PAYMENT";
    }

    double getSignedAmount() const {
        return (type == OperationType::Charge) ? -amount : amount;
    }
};

string trim(const string& value) {
    const string whitespace = " \t\n\r";
    size_t start = value.find_first_not_of(whitespace);
    if (start == string::npos) return "";
    size_t end = value.find_last_not_of(whitespace);
    return value.substr(start, end - start + 1);
}

string sanitizeForCsv(string value) {
    value = trim(value);
    std::replace(value.begin(), value.end(), ';', ',');
    std::replace(value.begin(), value.end(), '\n', ' ');
    std::replace(value.begin(), value.end(), '\r', ' ');
    return value;
}

bool isPositiveAmount(double amount) {
    return std::isfinite(amount) && amount > 0.0;
}

bool isLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

bool isValidDate(const string& date) {
    if (date.size() != 10) return false;
    if (date.at(4) != '-' || date.at(7) != '-') return false;

    for (size_t i = 0; i < date.size(); ++i) {
        if (i == 4 || i == 7) continue;
        if (!std::isdigit(static_cast<unsigned char>(date.at(i)))) {
            return false;
        }
    }

    int year = std::stoi(date.substr(0, 4));
    int month = std::stoi(date.substr(5, 2));
    int day = std::stoi(date.substr(8, 2));

    if (year < 2000 || year > 2100) return false;
    if (month < 1 || month > 12) return false;

    int daysInMonth[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (isLeapYear(year)) {
        daysInMonth[1] = 29;
    }

    return day >= 1 && day <= daysInMonth[month - 1];
}

class BillingAccount {
private:
    string id;
    string fullName;
    double balance;
    vector<Transaction> history;

public:
    BillingAccount()
        : id("0"), fullName("Неизвестный клиент"), balance(0.0) {}

    BillingAccount(const string& id_,
                   const string& fullName_,
                   double initialBalance = 0.0)
        : id(sanitizeForCsv(id_)),
          fullName(sanitizeForCsv(fullName_)),
          balance(std::isfinite(initialBalance) ? initialBalance : 0.0) {}

    const string& getId() const { return id; }
    const string& getFullName() const { return fullName; }
    double getBalance() const { return balance; }
    const vector<Transaction>& getHistory() const { return history; }

    bool hasDebt() const { return balance < -1e-9; }
    double getDebtAmount() const { return hasDebt() ? -balance : 0.0; }

    bool charge(double amount, const string& date, const string& comment = "Начисление за обучение") {
        if (!isPositiveAmount(amount) || !isValidDate(date)) return false;
        balance -= amount;
        history.emplace_back(OperationType::Charge, date, amount, sanitizeForCsv(comment));
        return true;
    }

    bool pay(double amount, const string& date, const string& comment = "Оплата обучения") {
        if (!isPositiveAmount(amount) || !isValidDate(date)) return false;
        balance += amount;
        history.emplace_back(OperationType::Payment, date, amount, sanitizeForCsv(comment));
        return true;
    }

    void restoreTransaction(const Transaction& tx) {
        history.push_back(tx);
    }

    void printInfo() const {
        cout << "ID клиента:  " << id << '\n';
        cout << "ФИО клиента: " << fullName << '\n';
        cout << fixed << setprecision(2);
        if (hasDebt()) {
            cout << "Статус:      Задолженность (" << getDebtAmount() << " руб.)" << '\n';
        } else if (balance > 1e-9) {
            cout << "Статус:      Аванс/переплата (" << balance << " руб.)" << '\n';
        } else {
            cout << "Статус:      Баланс 0.00 руб. Задолженность отсутствует." << '\n';
        }
    }

    void printHistory() const {
        cout << "\nИстория операций:" << '\n';
        if (history.empty()) {
            cout << "Операции отсутствуют." << '\n';
            return;
        }
        cout << fixed << setprecision(2);
        for (const auto& op : history) {
            cout << op.date << " | "
                 << left << setw(12) << op.getTypeAsString() << " | "
                 << right << setw(10) << op.amount << " руб. | "
                 << left << op.comment << '\n';
        }
    }
};
class BillingService {
private:
    vector<BillingAccount> accounts;
    string clientsFile;
    string transactionsFile;

public:
    BillingService(const string& clientsPath = "clients.csv",
                   const string& txPath = "transactions.csv")
        : clientsFile(clientsPath), transactionsFile(txPath) {}

    bool addAccount(const string& id, const string& fullName, double initialBalance = 0.0, bool autoSave = true) {
        string cleanId = sanitizeForCsv(id);
        string cleanFullName = sanitizeForCsv(fullName);
        if (cleanId.empty() || cleanFullName.empty()) return false;
        if (findById(cleanId) != nullptr) return false;
        accounts.emplace_back(cleanId, cleanFullName, initialBalance);
        if (autoSave) saveToFiles();
        return true;
    }

    BillingAccount* findById(const string& id) {
        string cleanId = trim(id);
        for (auto& account : accounts) {
            if (account.getId() == cleanId) return &account;
        }
        return nullptr;
    }

    const BillingAccount* findById(const string& id) const {
        string cleanId = trim(id);
        for (const auto& account : accounts) {
            if (account.getId() == cleanId) return &account;
        }
        return nullptr;
    }

    bool chargeToAccount(const string& id, double amount, const string& date, const string& comment = "Начисление за обучение", bool autoSave = true) {
        BillingAccount* account = findById(id);
        if (account == nullptr) return false;
        bool ok = account->charge(amount, date, comment);
        if (ok && autoSave) saveToFiles();
        return ok;
    }

    bool payToAccount(const string& id, double amount, const string& date, const string& comment = "Оплата обучения", bool autoSave = true) {
        BillingAccount* account = findById(id);
        if (account == nullptr) return false;
        bool ok = account->pay(amount, date, comment);
        if (ok && autoSave) saveToFiles();
        return ok;
    }

    vector<const BillingAccount*> getDebtors() const {
        vector<const BillingAccount*> debtors;
        for (const auto& account : accounts) {
            if (account.hasDebt()) debtors.push_back(&account);
        }
        return debtors;
    }

    double getTotalDebt() const {
        double totalDebt = 0.0;
        for (const auto& account : accounts) totalDebt += account.getDebtAmount();
        return totalDebt;
    }

       bool saveToFiles() const {
        ofstream cOut(clientsFile, ios::binary);
        ofstream tOut(transactionsFile, ios::binary);
        if (!cOut.is_open() || !tOut.is_open()) return false;

        // Записываем UTF-8 BOM, чтобы Excel корректно отображал кириллицу
        const char bom[] = { '\xEF', '\xBB', '\xBF' };
        cOut.write(bom, 3);
        tOut.write(bom, 3);

        cOut << "ID;FullName;Balance\n";
        tOut << "ClientID;Type;Date;Amount;Comment\n";
        cOut << fixed << setprecision(2);
        tOut << fixed << setprecision(2);

        for (const auto& acc : accounts) {
            cOut << acc.getId() << ";" << acc.getFullName() << ";" << acc.getBalance() << "\n";
            for (const auto& tx : acc.getHistory()) {
                tOut << acc.getId() << ";" << tx.getTypeCode() << ";" << tx.date << ";" << tx.amount << ";" << tx.comment << "\n";
            }
        }
        return true;
    }

    bool loadFromFiles() {
        ifstream cIn(clientsFile);
        if (!cIn.is_open()) return false;

        accounts.clear();
        string line;
        getline(cIn, line);

        while (getline(cIn, line)) {
            if (trim(line).empty()) continue;
            stringstream ss(line);
            string id, name, balStr;
            if (getline(ss, id, ';') && getline(ss, name, ';') && getline(ss, balStr, ';')) {
                try {
                    accounts.emplace_back(id, name, stod(balStr));
                } catch (...) { continue; }
            }
        }

        ifstream tIn(transactionsFile);
        if (tIn.is_open()) {
            getline(tIn, line);
            while (getline(tIn, line)) {
                if (trim(line).empty()) continue;
                stringstream ss(line);
                string clientId, typeCode, date, amountStr, comment;
                if (getline(ss, clientId, ';') && getline(ss, typeCode, ';') && getline(ss, date, ';') && getline(ss, amountStr, ';') && getline(ss, comment)) {
                    BillingAccount* acc = findById(clientId);
                    if (acc != nullptr) {
                        try {
                            OperationType type = (typeCode == "CHARGE") ? OperationType::Charge : OperationType::Payment;
                            acc->restoreTransaction(Transaction(type, date, stod(amountStr), comment));
                        } catch (...) { continue; }
                    }
                }
            }
        }
        return true;
    }

    void loadDemoData() {
        accounts.clear();
        addAccount("1001", "Иванов Иван Иванович", 0.0, false);
        chargeToAccount("1001", 50000.0, "2026-09-01", "Начисление за 1 семестр", false);
        payToAccount("1001", 20000.0, "2026-09-05", "Частичная оплата по договору", false);

        addAccount("1002", "Петров Петр Петрович", 0.0, false);
        chargeToAccount("1002", 40000.0, "2026-09-01", "Начисление за 1 семестр", false);
        payToAccount("1002", 40000.0, "2026-09-10", "Полная оплата обучения", false);

        addAccount("1003", "Сидорова Анна Сергеевна", 0.0, false);
        chargeToAccount("1003", 35000.0, "2026-09-01", "Начисление за 1 семестр", false);
        payToAccount("1003", 15000.0, "2026-09-12", "Оплата материнским капиталом", false);
        saveToFiles();
    }

	void printAllAccounts() const {
        cout << "\nСписок клиентов:" << '\n';
        if (accounts.empty()) {
            cout << "Клиенты отсутствуют." << '\n';
            return;
        }
        cout << string(72, '-') << '\n';
        for (const auto& account : accounts) {
            cout << "ID: " << left << setw(6) << account.getId()
                 << " | Баланс: " << right << setw(10) << fixed << setprecision(2) << account.getBalance() << " руб."
                 << " | " << left << setw(9) << (account.hasDebt() ? "Долг" : "Нет долга")
                 << " | ФИО: " << account.getFullName() << '\n';
        }
        cout << string(72, '-') << '\n';
    }

    void printDebtors() const {
        vector<const BillingAccount*> debtors = getDebtors();
        if (debtors.empty()) {
            cout << "\nДолжники отсутствуют." << '\n';
            return;
        }
        cout << "\nСписок должников:" << '\n';
        for (const auto* account : debtors) {
            cout << "ID: " << account->getId() << " | ФИО: " << account->getFullName()
                 << " | Долг: " << fixed << setprecision(2) << account->getDebtAmount() << " руб." << '\n';
        }
        cout << "Общая сумма задолженности: " << fixed << setprecision(2) << getTotalDebt() << " руб." << '\n';
    }
};

void printMenu() {
    cout << "\n=== Финтех-модуль учета платежей (v2.0 CSV) ===\n";
    cout << "1. Добавить клиента\n2. Добавить начисление\n3. Добавить оплату\n";
    cout << "4. Информация о клиенте и история\n5. Список должников\n6. Список всех клиентов\n";
    cout << "7. Загрузить демо-данные (перезапишет текущую базу)\n8. Самопроверка (12 юнит-тестов)\n0. Выход\n";
}

int readInt(const string& prompt) {
    int value;
    while (true) {
        cout << prompt;
        if (cin >> value) {
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            return value;
        }
        cout << "Некорректный ввод. Введите целое число.\n";
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
    }
}

double readAmount(const string& prompt) {
    double value;
    while (true) {
        cout << prompt;
        if (cin >> value) {
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            if (isPositiveAmount(value)) return value;
            cout << "Сумма должна быть больше нуля.\n";
        } else {
            cout << "Некорректный ввод. Введите число.\n";
            cin.clear();
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
        }
    }
}

string readNonEmptyLine(const string& prompt) {
    string value;
    while (true) {
        cout << prompt;
        getline(cin, value);
        value = trim(value);
        if (!value.empty()) return value;
        cout << "Значение не может быть пустым.\n";
    }
}

string readLineWithDefault(const string& prompt, const string& defaultVal) {
    cout << prompt << " [Enter = \"" << defaultVal << "\"]: ";
    string value;
    getline(cin, value);
    value = trim(value);
    return value.empty() ? defaultVal : value;
}

string readDate(const string& prompt) {
    string value;
    while (true) {
        cout << prompt;
        getline(cin, value);
        value = trim(value);
        if (isValidDate(value)) return value;
        cout << "Некорректная дата. Введите в формате ГГГГ-ММ-ДД (например, 2026-10-22).\n";
    }
}

void runSelfTest() {
    int passed = 0, total = 0;
    auto runTest = [&](bool condition, const string& testName) {
        ++total;
        if (condition) { ++passed; cout << "[PASS] " << testName << '\n'; }
        else { cout << "[FAIL] " << testName << '\n'; }
    };

    BillingAccount account("T1", "Тест Тест Тестович");
    runTest(account.getId() == "T1", "1. ID клиента корректен");
    runTest(std::abs(account.getBalance()) < 1e-9, "2. Начальный баланс равен нулю");
    runTest(account.charge(10000.0, "2026-10-01"), "3. Начисление 10000 руб. выполнено");
    runTest(std::abs(account.getBalance() + 10000.0) < 1e-9 && account.hasDebt(), "4. Баланс = -10000, долг зафиксирован");
    runTest(account.pay(4000.0, "2026-10-02") && std::abs(account.getDebtAmount() - 6000.0) < 1e-9, "5. Частичная оплата, остаток 6000 руб.");
    runTest(account.pay(6000.0, "2026-10-03") && !account.hasDebt(), "6. Полная оплата, долг закрыт");
    runTest(!account.charge(-100.0, "2026-10-04"), "7. Отрицательная сумма отклонена");
    runTest(!account.charge(100.0, "2026-02-29") && account.charge(100.0, "2024-02-29"), "8. Проверка високосных годов работает корректно");

    BillingService service("test_clients.csv", "test_tx.csv");
    bool serviceOk = service.addAccount("T2", "Сервис Сервис Сервисович") &&
                     service.chargeToAccount("T2", 5000.0, "2026-10-05") &&
                     service.payToAccount("T2", 2000.0, "2026-10-05");

    auto debtors = service.getDebtors();
    runTest(serviceOk && debtors.size() == 1 && debtors.at(0)->getId() == "T2", "9. Сервис корректно формирует список должников");
    runTest(std::abs(service.getTotalDebt() - 3000.0) < 1e-9, "10. Общая задолженность рассчитана верно");

    BillingService loadedService("test_clients.csv", "test_tx.csv");
    bool loadedOk = loadedService.loadFromFiles();
    const BillingAccount* loadedAcc = loadedService.findById("T2");
    runTest(loadedOk && loadedAcc != nullptr && std::abs(loadedAcc->getDebtAmount() - 3000.0) < 1e-9, "11. Сохранение и загрузка клиентов из CSV");
    runTest(loadedAcc != nullptr && loadedAcc->getHistory().size() == 2, "12. Сохранение и загрузка истории транзакций из CSV");

    std::remove("test_clients.csv");
    std::remove("test_tx.csv");
    cout << "\nИтог юнит-прогона: " << passed << "/" << total << " [PASS]\n";
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    if (argc > 1 && string(*(argv + 1)) == "--selftest") {
        runSelfTest();
        return 0;
    }

    BillingService service;
    if (service.loadFromFiles()) {
        cout << "[Система] Данные успешно загружены из локальной базы (clients.csv).\n";
    } else {
        cout << "[Система] Локальная база не найдена. Будет создана при добавлении данных.\n";
    }

    while (true) {
        printMenu();
        int choice = readInt("Выберите пункт меню: ");
        switch (choice) {
            case 1: {
                string id = readNonEmptyLine("Введите ID клиента: ");
                string fullName = readNonEmptyLine("Введите ФИО клиента: ");
                if (service.addAccount(id, fullName)) cout << "Клиент успешно добавлен и сохранен.\n";
                else cout << "Ошибка добавления. Возможно, такой ID уже существует.\n";
                break;
            }
            case 2: {
                string id = readNonEmptyLine("Введите ID клиента: ");
                double amount = readAmount("Введите сумму начисления: ");
                string date = readDate("Введите дату операции (ГГГГ-ММ-ДД): ");
                string comment = readLineWithDefault("Введите комментарий", "Начисление за обучение");
                if (service.chargeToAccount(id, amount, date, comment)) {
                    cout << "Начисление успешно выполнено.\n";
                    if (const auto* acc = service.findById(id)) acc->printInfo();
                } else cout << "Ошибка начисления. Проверьте ID клиента.\n";
                break;
            }
            case 3: {
                string id = readNonEmptyLine("Введите ID клиента: ");
                double amount = readAmount("Введите сумму оплаты: ");
                string date = readDate("Введите дату операции (ГГГГ-ММ-ДД): ");
                string comment = readLineWithDefault("Введите комментарий", "Оплата обучения");
                if (service.payToAccount(id, amount, date, comment)) {
                    cout << "Оплата успешно выполнена.\n";
                    if (const auto* acc = service.findById(id)) acc->printInfo();
                } else cout << "Ошибка оплаты. Проверьте ID клиента.\n";
                break;
            }
            case 4: {
                string id = readNonEmptyLine("Введите ID клиента: ");
                const auto* acc = service.findById(id);
                if (!acc) { cout << "Клиент с таким ID не найден.\n"; break; }
                acc->printInfo();
                acc->printHistory();
                break;
            }
            case 5: service.printDebtors(); break;
            case 6: service.printAllAccounts(); break;
            case 7: service.loadDemoData(); cout << "Демо-данные загружены и сохранены в CSV.\n"; break;
            case 8: runSelfTest(); break;
            case 0: cout << "Выход из программы.\n"; return 0;
            default: cout << "Неизвестный пункт меню.\n"; break;
        }
    }
    return 0;
}
