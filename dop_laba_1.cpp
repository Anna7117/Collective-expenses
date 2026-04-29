#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <windows.h>

using namespace std;

// Преобразует строку: заменяет несколько пробелов подряд на один пробел
string normalizeSpaces(const string& str) {
    string result;
    bool inSpace = false;
    for (char c : str) {
        if (isspace(c)) {
            if (!inSpace) {
                result += ' ';
                inSpace = true;
            }
        }
        else {
            result += c;
            inSpace = false;
        }
    }
    if (!result.empty() && result.back() == ' ') {
        result.pop_back();
    }
    return result;
}

// Разделяет строку на слова, используя пробелы как разделители
vector<string> split(const string& str) {
    vector<string> tokens;
    stringstream ss(str);
    string token;
    while (ss >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

// Читает первую строку файла: количество участников и их имена
// Заполняет вектор names и словарь nameToIndex (имя -> номер)
void readParticipants(ifstream& input, vector<string>& names, map<string, int>& nameToIndex) {
    string firstLine;

    // Пропуск пустых строк в начале файла
    while (getline(input, firstLine)) {
        firstLine = normalizeSpaces(firstLine);
        if (!firstLine.empty()) break;
    }

    stringstream ss(firstLine);
    int n;
    ss >> n;

    names.resize(n);
    for (int i = 0; i < n; i++) {
        ss >> names[i];
        nameToIndex[names[i]] = i;
    }
}

// Анализирует одну строку с тратой
// Определяет: кто заплатил, сумму, кого исключили из траты
void parseExpenseLine(const string& line, const map<string, int>& nameToIndex,
    string& payer, double& amount, vector<bool>& isExcluded) {

    string normalized = normalizeSpaces(line);
    vector<string> tokens = split(normalized);

    payer = tokens[0];
    amount = stod(tokens[1]);

    // Сброс массива исключённых (все не исключены)
    for (size_t i = 0; i < isExcluded.size(); i++) {
        isExcluded[i] = false;
    }

    // Поиск символа "/" в строке
    int startPos = 2;
    bool slashFound = false;

    for (size_t i = 2; i < tokens.size(); i++) {
        if (tokens[i] == "/") {
            slashFound = true;
            startPos = i + 1;  // исключённые начинаются после "/"
            break;
        }
    }

    // Если "/" не найден, но есть дополнительные слова - это исключённые
    if (!slashFound && tokens.size() > 2) {
        startPos = 2;
    }

    // Заполнение массива исключённых
    for (size_t i = startPos; i < tokens.size(); i++) {
        string name = tokens[i];
        // Удаление запятой в конце имени (если есть)
        if (!name.empty() && name.back() == ',') {
            name.pop_back();
        }

        auto it = nameToIndex.find(name);
        if (it != nameToIndex.end()) {
            isExcluded[it->second] = true;
        }
    }
}

// Обработка всех трат из файла
// Заполняет массивы spent (реально потрачено) и should (должен был потратить)
void processAllExpenses(ifstream& input, vector<double>& spent, vector<double>& should,
    const vector<string>& names, const map<string, int>& nameToIndex) {

    string line;
    int n = names.size();

    while (getline(input, line)) {
        line = normalizeSpaces(line);
        if (line.empty()) continue;

        string payer;
        double amount;
        vector<bool> isExcluded(n, false);

        parseExpenseLine(line, nameToIndex, payer, amount, isExcluded);

        // Увеличение суммы потраченного у плательщика
        int payerIdx = nameToIndex.at(payer);
        spent[payerIdx] += amount;

        // Подсчёт количества участников траты (не исключённых)
        int includedCount = 0;
        for (int i = 0; i < n; i++) {
            if (!isExcluded[i]) includedCount++;
        }

        if (includedCount > 0) {
            double share = amount / includedCount;  // доля каждого участника
            // Распределение доли между всеми участниками траты
            for (int i = 0; i < n; i++) {
                if (!isExcluded[i]) {
                    should[i] += share;
                }
            }
        }
    }
}

// Вывод первой части отчёта: имя, суммарные расходы, норма (должен был потратить)
void printSpentAndShould(ofstream& output, const vector<string>& names,
    const vector<double>& spent, const vector<double>& should) {
    for (size_t i = 0; i < names.size(); i++) {
        output << fixed << setprecision(1)
            << names[i] << " " << spent[i] << " " << should[i] << endl;
    }
}

// Расчёт и вывод транзакций (кто кому и сколько должен перевести)
void printTransactions(ofstream& output, const vector<string>& names,
    const vector<double>& spent, const vector<double>& should) {
    int n = names.size();

    // Расчёт баланса: потратил - норма
    vector<double> balance(n);
    for (int i = 0; i < n; i++) {
        balance[i] = spent[i] - should[i];
    }

    // Разделение участников на должников (баланс < 0) и кредиторов (баланс > 0)
    vector<int> debtors;      // индексы должников
    vector<int> creditors;    // индексы кредиторов
    vector<double> debtAmounts;
    vector<double> creditAmounts;

    for (int i = 0; i < n; i++) {
        if (balance[i] > 0.001) {
            creditors.push_back(i);
            creditAmounts.push_back(balance[i]);
        }
        else if (balance[i] < -0.001) {
            debtors.push_back(i);
            debtAmounts.push_back(-balance[i]);
        }
    }

    // Формирование списка переводов (жадный алгоритм)
    int d = 0;  // индекс текущего должника
    int c = 0;  // индекс текущего кредитора

    while (d < debtors.size() && c < creditors.size()) {
        double transfer = min(debtAmounts[d], creditAmounts[c]);

        output << fixed << setprecision(1)
            << names[debtors[d]] << " " << transfer << " " << names[creditors[c]] << endl;

        debtAmounts[d] -= transfer;
        creditAmounts[c] -= transfer;

        if (debtAmounts[d] < 0.001) d++;
        if (creditAmounts[c] < 0.001) c++;
    }
}

int main() {
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);

    ifstream input("input.txt");
    ofstream output("output.txt");

    // Проверка: удалось ли открыть входной файл
    if (!input.is_open()) {
        cout << "Ошибка: не удалось открыть файл input.txt" << endl;
        cout << "Убедитесь, что файл находится в той же папке, что и программа" << endl;
        return 1;
    }

    // Чтение участников
    vector<string> names;
    map<string, int> nameToIndex;
    readParticipants(input, names, nameToIndex);

    int n = names.size();

    // Инициализация массивов расходов нулями
    vector<double> spent(n, 0.0);
    vector<double> should(n, 0.0);

    // 3. Обработка всех трат
    processAllExpenses(input, spent, should, names, nameToIndex);

    // Вывод результатов
    printSpentAndShould(output, names, spent, should);
    printTransactions(output, names, spent, should);

    input.close();
    output.close();

    cout << "Результат сохранен в файл output.txt" << endl;

    return 0;
}