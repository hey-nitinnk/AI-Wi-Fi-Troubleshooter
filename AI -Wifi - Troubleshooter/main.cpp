#include <iostream>
#include <fstream>
#include <string>
#include <cstdlib>
#include <cstdio>
#include <vector>
#include <cctype>
#include <windows.h>
#include <winsock2.h>

using namespace std;


// ============================================================
// NETWORK RESULT
// ============================================================

struct NetworkResult {

    bool internetConnected = false;
    bool dnsWorking = false;

    int averagePing = -1;
    int packetLoss = 100;

    string ipAddress = "Unknown";
    string hostname = "Unknown";

    int healthScore = 0;
};


// ============================================================
// GET HOSTNAME
// ============================================================

string getHostname() {

    char hostname[256];

    if (gethostname(hostname, sizeof(hostname)) == 0)
        return string(hostname);

    return "Unknown";
}


// ============================================================
// GET LOCAL IP
// ============================================================

string getIPAddress() {

    system("ipconfig | findstr /i \"IPv4\" > ip.txt");

    ifstream file("ip.txt");

    string line;

    while (getline(file, line)) {

        size_t pos = line.find("IPv4");

        if (pos != string::npos) {

            size_t colon = line.find(":");

            if (colon != string::npos) {

                string ip = line.substr(colon + 1);

                while (!ip.empty() && ip[0] == ' ')
                    ip.erase(0, 1);

                file.close();

                remove("ip.txt");

                return ip;
            }
        }
    }

    file.close();

    remove("ip.txt");

    return "Unknown";
}


// ============================================================
// INTERNET CHECK
// ============================================================

bool checkInternet() {

    cout << "\n[1] Checking Internet connection...\n";

    int result =
        system("ping -n 1 8.8.8.8 > nul");

    if (result == 0) {

        cout << "    Internet : CONNECTED\n";

        return true;
    }

    cout << "    Internet : NOT CONNECTED\n";

    return false;
}


// ============================================================
// DNS CHECK
// ============================================================

bool checkDNS() {

    cout << "\n[2] Checking DNS...\n";

    int result =
        system("ping -n 1 google.com > nul");

    if (result == 0) {

        cout << "    DNS : WORKING\n";

        return true;
    }

    cout << "    DNS : NOT WORKING\n";

    return false;
}


// ============================================================
// PING TEST
// ============================================================

void checkPing(NetworkResult &result) {

    cout << "\n[3] Checking latency and packet loss...\n";

    system("ping -n 10 8.8.8.8 > ping.txt");

    ifstream file("ping.txt");

    string line;

    int totalPing = 0;

    int successful = 0;

    while (getline(file, line)) {

        size_t pos = line.find("time=");

        if (pos != string::npos) {

            pos += 5;

            string number;

            while (
                pos < line.length() &&
                isdigit(line[pos])
            ) {

                number += line[pos];

                pos++;
            }

            if (!number.empty()) {

                totalPing += stoi(number);

                successful++;
            }
        }


        // Windows sometimes returns time<1ms

        if (line.find("time<1ms") != string::npos) {

            totalPing += 1;

            successful++;
        }
    }

    file.close();


    if (successful > 0)
        result.averagePing =
            totalPing / successful;


    result.packetLoss =
        100 - (successful * 100 / 10);


    cout << "    Average Ping : ";

    if (result.averagePing >= 0)
        cout << result.averagePing << " ms\n";
    else
        cout << "Unknown\n";


    cout << "    Packet Loss  : "
         << result.packetLoss
         << "%\n";
}


// ============================================================
// HEALTH SCORE
// ============================================================

int calculateHealth(
    bool internet,
    bool dns,
    int ping,
    int packetLoss
) {

    int score = 100;


    if (!internet)
        score -= 60;


    if (!dns)
        score -= 20;


    if (ping > 200)
        score -= 30;

    else if (ping > 100)
        score -= 15;

    else if (ping > 50)
        score -= 5;


    if (packetLoss > 20)
        score -= 30;

    else if (packetLoss > 10)
        score -= 20;

    else if (packetLoss > 5)
        score -= 10;


    if (score < 0)
        score = 0;


    return score;
}


// ============================================================
// AI REQUEST
// ============================================================

string askAI(
    const NetworkResult &network
) {

    cout << "\n[5] Sending network data to Local AI...\n";

    // --------------------------------------------------------
    // Create prompt
    // --------------------------------------------------------

    string prompt =
        "You are an expert Wi-Fi troubleshooting assistant. "
        "Analyze this network diagnostic data.\n\n"

        "Internet connected: "
        + string(network.internetConnected ? "Yes" : "No")

        + "\nDNS working: "
        + string(network.dnsWorking ? "Yes" : "No")

        + "\nAverage ping: "
        + to_string(network.averagePing)
        + " ms"

        + "\nPacket loss: "
        + to_string(network.packetLoss)
        + "%"

        + "\nHealth score: "
        + to_string(network.healthScore)
        + "/100"

        + "\n\nGive:\n"
        "1. Main problem\n"
        "2. Possible cause\n"
        "3. Three practical solutions\n"
        "Keep the answer short and easy to understand.";


    // --------------------------------------------------------
    // Escape quotes for JSON
    // --------------------------------------------------------

    string escaped;

    for (char c : prompt) {

        if (c == '"')
            escaped += "\\\"";

        else if (c == '\n')
            escaped += "\\n";

        else
            escaped += c;
    }


    // --------------------------------------------------------
    // JSON body
    // --------------------------------------------------------

    string json =
        "{\"model\":\"llama3.2:3b\","
        "\"prompt\":\""
        + escaped +
        "\",\"stream\":false}";


    // --------------------------------------------------------
    // Save JSON temporarily
    // --------------------------------------------------------

    ofstream jsonFile("ai_request.json");

    jsonFile << json;

    jsonFile.close();


    // --------------------------------------------------------
    // Call Ollama API using CURL
    // --------------------------------------------------------

    system(
        "curl.exe -s "
        "http://localhost:11434/api/generate "
        "-H \"Content-Type: application/json\" "
        "--data-binary @ai_request.json "
        "> ai_response.json"
    );


    // --------------------------------------------------------
    // Read response
    // --------------------------------------------------------

    ifstream responseFile(
        "ai_response.json"
    );

    string response;

    string line;

    while (getline(responseFile, line))
        response += line;

    responseFile.close();


    remove("ai_request.json");


    // --------------------------------------------------------
    // Extract AI response
    // --------------------------------------------------------

    size_t position =
        response.find("\"response\":\"");


    if (position == string::npos) {

        remove("ai_response.json");

        return "AI response could not be received.";
    }


    position += 12;


    string answer;


    while (
        position < response.length()
    ) {

        if (
            response[position] == '"' &&
            response[position - 1] != '\\'
        )
            break;


        answer += response[position];

        position++;
    }


    // --------------------------------------------------------
    // Clean JSON escape characters
    // --------------------------------------------------------

    string cleaned;

    for (
        size_t i = 0;
        i < answer.length();
        i++
    ) {

        if (
            answer[i] == '\\' &&
            i + 1 < answer.length()
        ) {

            if (answer[i + 1] == 'n') {

                cleaned += '\n';

                i++;

            }
            else if (answer[i + 1] == '"') {

                cleaned += '"';

                i++;

            }
            else {

                cleaned += answer[i];
            }

        }
        else {

            cleaned += answer[i];
        }
    }


    remove("ai_response.json");


    return cleaned;
}


// ============================================================
// MAIN
// ============================================================

int main() {

    NetworkResult result;


    // --------------------------------------------------------
    // HEADER
    // --------------------------------------------------------

    cout << "\n\n";

    cout <<
    "==================================================\n";

    cout <<
    "             AI WI-FI TROUBLESHOOTER\n";

    cout <<
    "==================================================\n";

    cout <<
    "\nIntelligent Network Diagnostic System\n";


    // --------------------------------------------------------
    // DEVICE INFORMATION
    // --------------------------------------------------------

    result.hostname =
        getHostname();

    result.ipAddress =
        getIPAddress();


    cout <<
    "\nDEVICE INFORMATION\n";

    cout <<
    "--------------------------------------------------\n";

    cout <<
    "Hostname   : "
    << result.hostname
    << "\n";

    cout <<
    "IP Address : "
    << result.ipAddress
    << "\n";


    // --------------------------------------------------------
    // NETWORK TESTS
    // --------------------------------------------------------

    result.internetConnected =
        checkInternet();


    result.dnsWorking =
        checkDNS();


    if (result.internetConnected)
        checkPing(result);

    else {

        result.averagePing = -1;

        result.packetLoss = 100;
    }


    // --------------------------------------------------------
    // HEALTH SCORE
    // --------------------------------------------------------

    result.healthScore =
        calculateHealth(
            result.internetConnected,
            result.dnsWorking,
            result.averagePing,
            result.packetLoss
        );


    cout <<
    "\n[4] Network Health Score : "
    << result.healthScore
    << "/100\n";


    // --------------------------------------------------------
    // AI
    // --------------------------------------------------------

    string aiAnswer =
        askAI(result);


    // --------------------------------------------------------
    // DISPLAY AI RESULT
    // --------------------------------------------------------

    cout <<
    "\n\n";

    cout <<
    "==================================================\n";

    cout <<
    "                 AI DIAGNOSIS\n";

    cout <<
    "==================================================\n\n";


    cout <<
    aiAnswer
    << "\n";


    // --------------------------------------------------------
    // SAVE REPORT
    // --------------------------------------------------------

    ofstream report(
        "wifi_ai_report.txt"
    );


    report <<
    "AI WI-FI TROUBLESHOOTER REPORT\n\n";


    report <<
    "Hostname: "
    << result.hostname
    << "\n";


    report <<
    "IP Address: "
    << result.ipAddress
    << "\n";


    report <<
    "Internet: "
    << (
        result.internetConnected
        ? "Connected"
        : "Not Connected"
    )
    << "\n";


    report <<
    "DNS: "
    << (
        result.dnsWorking
        ? "Working"
        : "Not Working"
    )
    << "\n";


    report <<
    "Average Ping: "
    << result.averagePing
    << " ms\n";


    report <<
    "Packet Loss: "
    << result.packetLoss
    << "%\n";


    report <<
    "Health Score: "
    << result.healthScore
    << "/100\n\n";


    report <<
    "AI Diagnosis:\n";

    report <<
    aiAnswer
    << "\n";


    report.close();


    cout <<
    "\n--------------------------------------------------\n";

    cout <<
    "Report saved: wifi_ai_report.txt\n";

    cout <<
    "--------------------------------------------------\n";


    cout <<
    "\nPress Enter to exit...";

    cin.ignore();

    cin.get();


    return 0;
}