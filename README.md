# EVORA – Campus Lost & Found

A C++ data structures project for the University of Lahore, BSCS, Semester 4.

| Group member | SAP ID |
| --- | --- |
| Shehram Ali Zain | 70182293 |
| Syed Ghayoor Abbas | 70182288 |

Students can browse lost and found reports, filter by location and category, message a finder, submit ownership evidence and confirm a return. A found report requires a photo. Both people confirm the handover.

## Run on Windows

1. Install Visual Studio Build Tools with Desktop development with C++ and the Windows SDK.
2. Clone this repository or extract the downloaded ZIP. Open the project folder.
3. Double-click START.cmd and leave its console open. The first launch compiles the server.
4. Visit http://127.0.0.1:8792/ if the browser does not open. Press Ctrl+C in the console to stop.

## Classroom examples

A fresh download opens with 16 sample reports and photos. These are practice scenarios, not verified campus incidents. The photos come from the project team's supplied collection. The two charger reports show a completed return.

To try both sides on one laptop, sign in as owner@example.invalid in a regular window and finder@example.invalid in a private window. The shared classroom password for both is ClassDemo26. Anyone using this copy can access those two example accounts. Keep real information out of their chats.

Existing installations keep their records. To see the examples on another laptop, extract the latest ZIP into a new empty folder, stop any older EVORA server with Ctrl+C and run START.cmd in the new folder. Each copy saves changes locally. To start empty, remove the examples folder before the first launch.

 Use test information only. This is a local classroom application. Student status is not verified by the university.

## Demo and tests

[Watch or download the short walkthrough](demo.webm)

Run this command from PowerShell in the project folder.

~~~powershell
.\START.cmd test
~~~

The demo program in src/tests.cpp uses temporary data. It exercises collisions, queue order, matching, accounts, reports, messages, claims and returns. Look for six PASS lines.

## How the code works

main.cpp starts the server or runs tests. src/DataStructures.h implements the algorithms below. src/System.h connects them to student actions.

| Structure or algorithm | Use |
| --- | --- |
| Singly linked list | Store and traverse reports |
| Hash table with chaining | Find reports by ID using ID % 101 |
| FIFO queue | Review claims in submission order |
| Stack | Undo the latest eligible return |
| Max heap | Rank possible matches by score |
| Insertion sort | Order reports by publication ID |

src/Server.h handles local browser requests and src/FileHandling.h loads and saves records. The web folder contains HTML, CSS and JavaScript. Runtime files in data/records.txt and uploads/ stay on the local computer. Only the campus location list is tracked from data/.

The libraries folder includes cpp-httplib and nlohmann/json with their licenses.
