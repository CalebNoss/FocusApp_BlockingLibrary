#include <windows.h>
#include <cstdlib>
#include <cstdio>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>
#include <unordered_map>
#include <algorithm>
#pragma comment(lib, "winmm.lib")


BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {

	if (!IsWindowVisible(hwnd)) return TRUE;

	if (GetAncestor(hwnd, GA_ROOTOWNER) != hwnd) return TRUE;

	LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
	if (exStyle & WS_EX_TOOLWINDOW) return TRUE;

	wchar_t title[256*4] = {};
	if (!GetWindowTextW(hwnd, title, 256*4)) return TRUE; // if name is empty; skip it

	DWORD pid = 0;
	GetWindowThreadProcessId(hwnd, &pid);

	std::wofstream& startupFile = *reinterpret_cast<std::wofstream*>(lParam);
	startupFile << title << L": " << (uintptr_t)hwnd << L" " << pid << L"\n";

	return TRUE;
}


extern "C" __declspec(dllexport) bool RunStart()
{
	std::wofstream currentLog("currentSessionBlocked.txt", std::wofstream::app);
	currentLog.imbue(std::locale("en_US.UTF-8"));
	currentLog.close();
	std::wofstream permanentLog("permanentBlockedLog.txt", std::wofstream::app);
	permanentLog.imbue(std::locale("en_US.UTF-8"));
	permanentLog.close();
	std::wofstream startupFile("startingPrograms.txt");
	startupFile.imbue(std::locale("en_US.UTF-8"));
	if (startupFile.is_open()) {
		EnumWindows(EnumWindowsProc, reinterpret_cast<LPARAM>(&startupFile));
		startupFile.close();
		return TRUE;
	}
	else {
		std::cout << "Unable to open or create startingPrograms.txt file" << std::endl;
		return FALSE;
	}
	for (int i = 10; i > 0; i--) {
		std::wofstream startupFile("programsLog" + std::to_string(i) + ".txt", std::ofstream::out | std::ofstream::trunc);
		startupFile.imbue(std::locale("en_US.UTF-8"));
		if (startupFile.is_open()) {
			startupFile.close();
		}
		else {
			std::cout << "Unable to open or create programsLog" + std::to_string(i) + ".txt file" << std::endl;
			return FALSE;
		}
	}

}


extern "C" __declspec(dllexport) bool RunEnd()
{
	// clear startingPrograms.txt
	std::wofstream startupFile("startingPrograms.txt", std::ofstream::out | std::ofstream::trunc);
	startupFile.imbue(std::locale("en_US.UTF-8"));
	if (startupFile.is_open()) {
		startupFile.close();
	}
	else {
		std::cout << "Unable to open or create startingPrograms.txt file" << std::endl;
		return FALSE;
	}
	// clear program logs
	for (int i = 10; i > 0; i--) {
		std::wofstream logFile("programsLog" + std::to_string(i) + ".txt", std::ofstream::out | std::ofstream::trunc);
		logFile.imbue(std::locale("en_US.UTF-8"));
		if (logFile.is_open()) {
			logFile.close();
		}
		else {
			std::cout << "Unable to open or create programsLog" + std::to_string(i) + ".txt file" << std::endl;
			return FALSE;
		}
	}
	// open permanent log for reading
	std::wifstream permanentLogReading("permanentBlockedLog.txt");
	permanentLogReading.imbue(std::locale("en_US.UTF-8"));
	if (permanentLogReading.is_open()) {
		// continue as normal
	}
	else {
		std::cout << "Unable to open or create file" << std::endl;
		return FALSE;
	}
	// open current session log for reading
	std::wifstream currentLogReading("currentSessionBlocked.txt");
	currentLogReading.imbue(std::locale("en_US.UTF-8"));
	if (currentLogReading.is_open()) {
		// continue as normal
	}
	else {
		std::cout << "Unable to open or create file" << std::endl;
		return FALSE;
	}

	std::unordered_map<std::wstring, int> blockedRecord;
	std::wstring line;

	// read permanentLog while there are lines
	while (std::getline(permanentLogReading, line)) {
		std::wstring name;
		int count;
		// get title first
		size_t titleEnd = line.find(L": ");
		if (titleEnd == std::wstring::npos) continue; // if title is not found, bad line, skip
		name = line.substr(0, titleEnd);
		line = line.substr(titleEnd + 2);

		// get count
		std::wistringstream inputString(line);
		inputString >> count;
		blockedRecord[name] = count;
	}

	std::unordered_map<std::wstring, std::tuple<std::wstring, std::wstring>> currentBlockedRecord;

	// read currentLog while there are lines
	while (std::getline(currentLogReading, line)) {
		std::wstring pid, hwnd, name;
		// get title first
		size_t titleEnd = line.find(L": ");
		if (titleEnd == std::wstring::npos) continue; // if title is not found, bad line, skip
		name = line.substr(0, titleEnd);
		line = line.substr(titleEnd + 2);

		// get hwnd and pid
		std::wistringstream inputString(line);
		inputString >> hwnd >> pid;
		currentBlockedRecord[pid] = std::make_tuple(name, hwnd);
	}

	permanentLogReading.close();
	currentLogReading.close();

	// Perm log key is name of app
	std::wstring permStringName;

	// iterate through blocked list
	for (auto& application : currentBlockedRecord) {
		// permStringName is the name of the application itself, the parts following the final "- ", or the whole application if there is no "- " already in the file
		permStringName = (L"- " + std::get<0>(application.second));
		int lastDashIndex = permStringName.rfind(L"- ");
		if (lastDashIndex == std::wstring::npos) {
			std::cout << "Somehow no \"- \" in program name" << std::endl;
			return FALSE;
		}
		permStringName = permStringName.substr(lastDashIndex+2);

		// if not already in perm records, initialize to 1
		if (blockedRecord.find(permStringName) == blockedRecord.end()) {
			blockedRecord[permStringName] = 1;
		}
		else { // else increment
			blockedRecord[permStringName] = blockedRecord[permStringName]++;
		}
	}
	// rewrite permanent log with current values
	std::wofstream permanentLogWriting("permanentBlockedLog.txt", std::ofstream::out | std::ofstream::trunc);
	try {
		permanentLogWriting.imbue(std::locale("en_US.UTF-8"));
	} catch (const std::runtime_error& e) {
		return false;
	}
	if (permanentLogWriting.is_open()) {
		// continue as normal
	}
	else {
		std::cout << "Unable to open or create permanentBlockedLog.txt file" << std::endl;
		return FALSE;
	}
	for (auto& applicationRecord : blockedRecord) {
		permanentLogWriting << applicationRecord.first << L": " << std::to_wstring(applicationRecord.second) << L"\n";
	}
	permanentLogWriting.close(); 

	// open current session log to delete data in it
	std::wofstream currentSession("currentSessionBlocked.txt", std::ofstream::out | std::ofstream::trunc);
	currentSession.imbue(std::locale("en_US.UTF-8"));
	if (currentSession.is_open()) {
		// continue as normal
	}
	else {
		std::cout << "Unable to open or create currentSessionBlocked.txt file" << std::endl;
		return FALSE;
	}
	currentLogReading.close();


	return TRUE;
}


extern "C" __declspec(dllexport) bool RunMiddle()
{
	// define whitelisted programs
	std::vector<std::wstring> whitelist = {
		L"Mozilla Firefox",
		L"Google Chrome",
		L"Microsoft Edge",
		L"Word",
		L"Excel",
		L"PowerPoint",
		L"Adobe",
		L"Outlook",
		L"Notion",
		L"Spotify",
		L"Obsidian"
	};
	
	// open start file
	std::wifstream startupFile("startingPrograms.txt");
	startupFile.imbue(std::locale("en_US.UTF-8"));
	if (startupFile.is_open()) {
		// continue as normal
	}
	else {
		std::cout << "Unable to open or create startingPrograms.txt file" << std::endl;
		return FALSE;
	}

	// remove log 10
	std::remove("programsLog10.txt");

	// move all log files back
	for (int i = 9; i >= 1; i--) {
		if (std::rename(("programsLog" + std::to_string(i) + ".txt").c_str(), ("programsLog" + std::to_string(i + 1) + ".txt").c_str()) == 0) {
			// continue as normal
		}
		else {
			std::cout << "error renaming" << std::endl;
		}
	}

	// rewrite log1
	std::wofstream log1FileOutput("programsLog1.txt", std::ofstream::out | std::ofstream::trunc);
	log1FileOutput.imbue(std::locale("en_US.UTF-8"));
	if (log1FileOutput.is_open()) {
		EnumWindows(EnumWindowsProc, reinterpret_cast<LPARAM>(&log1FileOutput));
	}
	else {
		std::cout << "Unable to open or create programsLog1.txt file" << std::endl;
		return FALSE;
	}
	log1FileOutput.close();


	// open log10
	std::wifstream log10FileReading;
	log10FileReading.imbue(std::locale("en_US.UTF-8"));
	log10FileReading.open("programsLog10.txt");
	if (log10FileReading.is_open()) {
		// continue as normal
	}
	else {
		std::cout << "Unable to open or create programsLog10.txt file" << std::endl;
		return FALSE;
	}
	
	std::unordered_map<std::wstring, std::tuple<std::wstring, std::wstring>> currentBlockedApplications;
	std::wstring line;

	// open currentBlockedLog for reading
	std::wifstream currentLogReading;
	currentLogReading.imbue(std::locale("en_US.UTF-8"));
	currentLogReading.open("currentSessionBlocked.txt");
	if (currentLogReading.is_open()) {
		// read startupFile while there are lines
		while (std::getline(currentLogReading, line)) {
			std::wstring pid, hwnd, name;
			// get title first
			size_t titleEnd = line.find(L": ");
			if (titleEnd == std::wstring::npos) continue; // if title is not found, bad line, skip
			name = line.substr(0, titleEnd);
			line = line.substr(titleEnd + 2);

			// get hwnd and pid
			std::wistringstream inputString(line);
			inputString >> hwnd >> pid;
			currentBlockedApplications[pid] = std::make_tuple(name, hwnd);
		}
	}
	else {
		std::cout << "Unable to open or create currentSessionBlocked.txt file" << std::endl;
		return FALSE;
	}

	// open currentBlockedLog for writing
	std::wofstream currentLogWriting("currentSessionBlocked.txt", std::ofstream::app);
	currentLogWriting.imbue(std::locale("en_US.UTF-8"));
	if (currentLogWriting.is_open()) {
		// continue as normal
	}
	else {
		std::cout << "Unable to open or create currentSessionBlocked.txt file" << std::endl;
		return FALSE;
	}

	// open log2
	std::wifstream log2FileReading;
	log2FileReading.imbue(std::locale("en_US.UTF-8"));
	log2FileReading.open("programsLog2.txt");
	if (log2FileReading.is_open()) {
		// continue as normal
	}
	else {
		std::cout << "Unable to open or create programsLog2.txt file" << std::endl;
		return FALSE;
	}

	// test against log1
	std::wifstream log1FileReading;
	log1FileReading.imbue(std::locale("en_US.UTF-8"));
	log1FileReading.open("programsLog1.txt");
	if (log1FileReading.is_open()) {

		// map data is organized like this:
		// pid is key
		// name and then hwnd are stored in that order in the tuple
		std::unordered_map<std::wstring, std::tuple<std::wstring, std::wstring>> currentApplications;
		// read log1File while there are lines
		while (std::getline(log1FileReading, line))	{
			std::wstring pid, hwnd, name;
			// get title first
			size_t titleEnd = line.find(L": ");
			if (titleEnd == std::wstring::npos) continue; // if title is not found, bad line, skip
			name = line.substr(0, titleEnd);
			line = line.substr(titleEnd + 2);

			// get hwnd and pid
			std::wistringstream inputString(line);
			inputString >> hwnd >> pid;
			currentApplications[pid] = std::make_tuple(name, hwnd);
		}

		std::unordered_map<std::wstring, std::tuple<std::wstring, std::wstring>> log2Applications;
		// read log2File while there are lines
		while (std::getline(log2FileReading, line)) {
			std::wstring pid, hwnd, name;
			// get title first
			size_t titleEnd = line.find(L": ");
			if (titleEnd == std::wstring::npos) continue; // if title is not found, bad line, skip
			name = line.substr(0, titleEnd);
			line = line.substr(titleEnd + 2);

			// get hwnd and pid
			std::wistringstream inputString(line);
			inputString >> hwnd >> pid;
			log2Applications[pid] = std::make_tuple(name, hwnd);
		}

		std::unordered_map<std::wstring, std::tuple<std::wstring, std::wstring>> stubbornApplications;
		// read log10 while there are lines
		while (std::getline(log10FileReading, line)) {
			std::wstring pid, hwnd, name;
			// get title first
			size_t titleEnd = line.find(L": ");
			if (titleEnd == std::wstring::npos) continue; // if title is not found, bad line, skip
			name = line.substr(0, titleEnd);
			line = line.substr(titleEnd + 2);

			// get hwnd and pid
			std::wistringstream inputString(line);
			inputString >> hwnd >> pid;
			stubbornApplications[pid] = std::make_tuple(name, hwnd);
		}

		std::unordered_map<std::wstring, std::tuple<std::wstring, std::wstring>> initialApplications;
		// read startupFile while there are lines
		while (std::getline(startupFile, line)) {
			std::wstring pid, hwnd, name;
			// get title first
			size_t titleEnd = line.find(L": ");
			if (titleEnd == std::wstring::npos) continue; // if title is not found, bad line, skip
			name = line.substr(0, titleEnd);
			line = line.substr(titleEnd + 2);

			// get hwnd and pid
			std::wistringstream inputString(line);
			inputString >> hwnd >> pid;
			initialApplications[pid] = std::make_tuple(name, hwnd);
		}

		for (auto& application : currentApplications) {
			// if matching pid does not exist in initial applications
			if (initialApplications.find(application.first) == initialApplications.end()) {
				// convert hwnd from wstring back to hwnd
				std::wstring hwndStr = std::get<1>(application.second); // get as wstring
				hwndStr.erase(std::remove(hwndStr.begin(), hwndStr.end(), L','), hwndStr.end()); // remove commas from hwnd
				std::wistringstream conversionString(hwndStr);
				uintptr_t hwndVal;
				conversionString >> hwndVal; // convert to uintptr_t

				HWND hWnd = reinterpret_cast<HWND>(hwndVal); // convert to HWND

				if (!IsWindow(hWnd)) {
					std::wstring cmd = L"cmd.exe /c echo hwnd is: " + hwndStr;
					_wsystem(cmd.c_str());

					continue;
				}

				// if in blocked list, skip
				bool found = std::any_of(whitelist.begin(), whitelist.end(), [&](const std::wstring& whitelistedApp) {
					return std::get<0>(application.second).find(whitelistedApp) != std::wstring::npos;
				});
				if (found == true) {
					continue;
				}

				// add to blocked apps list if it doesn't already exist
				if (currentBlockedApplications.count(application.first) == 0) { // if there is no instance of current application in blocked list already
					currentBlockedApplications[application.first] = application.second; // add to list
					currentLogWriting << std::get<0>(application.second) << L": " << std::get<1>(application.second) << L" " << application.first << L"\n"; // write to file
				}

				// if first time it is being shut off
				if (log2Applications.count(application.first) == 0) {
					std::wstring audioFilePath = L"BadProgramNoise.wav";
					PlaySound(audioFilePath.c_str(), NULL, SND_FILENAME | SND_ASYNC);
				}

				// post close message
				SendMessage(hWnd, WM_CLOSE, 0, 0);

			}
		}

		// read stubborn applications when there are lines
		for (auto& application : stubbornApplications) {
			// if matching pid does not exist in initial applications && is in log1
			if (initialApplications.find(application.first) == initialApplications.end() && currentApplications.find(application.first) != currentApplications.end()) {
				// convert hwnd from wstring back to hwnd
				std::wstring hwndStr = std::get<1>(application.second); // get as wstring
				hwndStr.erase(std::remove(hwndStr.begin(), hwndStr.end(), L','), hwndStr.end()); // remove commas from hwnd
				std::wistringstream conversionString(hwndStr);
				uintptr_t hwndVal;
				conversionString >> hwndVal; // convert to uintptr_t
				
				HWND hWnd = reinterpret_cast<HWND>(hwndVal); // convert to HWND

				if (!IsWindow(hWnd)) {
					std::wstring cmd = L"cmd.exe /c echo hwnd is: " + hwndStr;
					_wsystem(cmd.c_str());

					continue;
				}

				// if in blocked list, skip
				bool found = std::any_of(whitelist.begin(), whitelist.end(), [&](const std::wstring& whitelistedApp) {
					return std::get<0>(application.second).find(whitelistedApp) != std::wstring::npos;
					});
				if (found == true) {
					continue;
				}

				// post close message
				SendMessage(hWnd, WM_QUIT, 0, 0);
			}
		}

		log1FileReading.close();
		log10FileReading.close();
		startupFile.close();
		currentLogReading.close();
		currentLogWriting.close();
		return TRUE;
	}
	else {
		std::cout << "Unable to open or create programsLog1.txt file" << std::endl;
		return FALSE;
	}
}


// pid stays the same across things, so that should be what I base stuff off of


/*
############	PLAN	############
Start function
	Get list of current programs (and chrome, excel, ppt, word, firefox, internet explorer, other known non-distraction apps)
	Save to startProgramsFile
Running function
	Get list of current programs, if any are there that are not in the startProgramsFile, call graceful exit
		if any are in runningProgramsFile10, call hard kill
	move files back and save programs to be shut down into file
		should be empty on start
		when the function gets called move everything from 9 -> 10, 8 -> 9, 7 -> 8, ..., 1 -> 2, new data -> 1
		move in reverse order like listed to avod overwriting data
End function
	Empty startProgramsFile and all runningProgramsFile
*/