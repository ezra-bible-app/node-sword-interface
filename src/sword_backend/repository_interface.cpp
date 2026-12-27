/* This file is part of node-sword-interface.

   Copyright (C) 2019 - 2026 Tobias Klein <contact@tklein.info>

   node-sword-interface is free software: you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation, either version 2 of the License, or
   (at your option) any later version.

   node-sword-interface is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of 
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
   See the GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with node-sword-interface. See the file COPYING.
   If not, see <http://www.gnu.org/licenses/>. */

// STD C++ includes
#include <iostream>
#include <sstream>
#include <map>

#ifdef __ANDROID__
#include <sys/cdefs.h>
#include <stdio.h>
#include <stdlib.h>
#else
#include <fstream>
#endif

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#include <regex>
#include <thread>
#include <chrono>
#include <cstdlib>

// Own includes
#include "repository_interface.hpp"
#include "sword_status_reporter.hpp"
#include "percentage_calc.hpp"
#include "string_helper.hpp"
#include "module_helper.hpp"
#include "mutex.hpp"
#include "node_install_mgr.hpp"

// Sword includes
#include <installmgr.h>
#include <swmodule.h>
#include <swmgr.h>
#include <remotetrans.h>

using namespace std;
using namespace sword;

static Mutex remoteSourceUpdateMutex;

// Debug tracing for refresh operations. Enable with environment variable NSI_DEBUG_REFRESH=1
static bool refreshDebugEnabled()
{
    static const bool enabled = getenv("NSI_DEBUG_REFRESH") != nullptr;
    return enabled;
}

static long long refreshTraceElapsedMs()
{
    static const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
}

#define REFRESH_TRACE(expr) \
    do { \
        if (refreshDebugEnabled()) { \
            std::ostringstream _trace; \
            _trace << "[refresh-debug +" << refreshTraceElapsedMs() << "ms][thread " \
                   << std::this_thread::get_id() << "] " << expr << "\n"; \
            std::cerr << _trace.str() << std::flush; \
        } \
    } while (0)

RepositoryInterface::RepositoryInterface(SwordStatusReporter& statusReporter,
                                         ModuleHelper& moduleHelper,
                                         ModuleStore& moduleStore,
                                         string customHomeDir,
                                         long timeoutMillis) 
    : _statusReporter(statusReporter), _moduleHelper(moduleHelper), _moduleStore(moduleStore)
{
    if (timeoutMillis <= 0) {
        cerr << "Warning: Invalid timeoutMillis value (" << timeoutMillis << "), using default (20000)" << endl;
        this->_timeoutMillis = 20000;
    } else {
        this->_timeoutMillis = timeoutMillis;
    }
    this->_fileSystemHelper.setCustomHomeDir(customHomeDir);
    this->resetMgr();
    remoteSourceUpdateMutex.init();
}

void RepositoryInterface::resetMgr()
{
    if (this->_installMgr != 0) {
        delete this->_installMgr;
    }

    // cout << "Initializing InstallMgr at " << this->_fileSystemHelper.getInstallMgrDir() << endl;

    this->_installMgr = new NodeInstallMgr(this->_fileSystemHelper.getInstallMgrDir().c_str(), &this->_statusReporter, this->_httpBridge);
    this->_installMgr->setUserDisclaimerConfirmed(true);

    this->_installMgr->setTimeoutMillis(this->_timeoutMillis);
}

int RepositoryInterface::refreshRepositoryConfig()
{
    //cout << "Refreshing repository configuration ... ";

    int ret = this->_installMgr->refreshRemoteSourceConfiguration();
    if (ret != 0) {
        cout << endl << "refreshRemoteSourceConfiguration returned " << ret << endl;
        return ret;
    }

    this->_installMgr->saveInstallConf();
    //cout << "done." << endl;
    return 0;
}

int RepositoryInterface::refreshRemoteSources(bool force, map<string, bool>* repoUpdateStatus, std::function<void(unsigned int progress)>* progressCallback)
{
    vector<future<int>> refreshFutures;
    this->_remoteSourceUpdateCount = 0;
    bool refreshSuccessful = true;

    REFRESH_TRACE("refreshRemoteSources: enter force=" << force
                  << " installMgr=" << (const void*)this->_installMgr
                  << " repoUpdateStatus=" << (const void*)repoUpdateStatus
                  << " progressCallback=" << (const void*)progressCallback);

    if (this->getRepoNames().size() == 0 || force) {
        REFRESH_TRACE("refreshRemoteSources: refreshing repository config");
        int ret = this->refreshRepositoryConfig();
        REFRESH_TRACE("refreshRemoteSources: refreshRepositoryConfig returned " << ret);
        if (ret != 0) {
            return -1;
        }

        // Force eBible.org to use HTTPS instead of FTP
        /*InstallSource* eBibleSource = this->getRemoteSource("eBible.org");
        if (eBibleSource != 0) {
            eBibleSource->type = "HTTPS";
            eBibleSource->source = "ebible.org";
        }*/

        vector<string> sourceNames = this->getRepoNames();
        this->_remoteSourceCount = sourceNames.size();
        REFRESH_TRACE("refreshRemoteSources: " << sourceNames.size() << " sources");

        // Create worker threads
        for (unsigned int i = 0; i < sourceNames.size(); i++) {
            REFRESH_TRACE("refreshRemoteSources: launching refresh for source " << i << " '" << sourceNames[i] << "'");
            refreshFutures.push_back(this->getRemoteSourceRefreshFuture(sourceNames[i], progressCallback));
        }

        // Wait for threads to finish
        for (unsigned int i = 0; i < refreshFutures.size(); i++) {
            REFRESH_TRACE("refreshRemoteSources: waiting for source " << i << " '" << sourceNames[i] << "'");

            if (refreshDebugEnabled()) {
                while (refreshFutures[i].wait_for(std::chrono::seconds(5)) != std::future_status::ready) {
                    string pending;
                    for (unsigned int j = i; j < refreshFutures.size(); j++) {
                        if (refreshFutures[j].wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
                            pending += " '" + sourceNames[j] + "'";
                        }
                    }
                    REFRESH_TRACE("refreshRemoteSources: STILL WAITING for source " << i << " '" << sourceNames[i]
                                  << "'; unfinished:" << pending);
                }
            }

            ret = refreshFutures[i].get();
            REFRESH_TRACE("refreshRemoteSources: source '" << sourceNames[i] << "' finished with " << ret);

            if (ret != 0) {
              refreshSuccessful = false;
            }

            if (repoUpdateStatus != 0) {
              (*repoUpdateStatus)[sourceNames[i]] = (ret == 0);
            }
        }
    }

    REFRESH_TRACE("refreshRemoteSources: exit successful=" << refreshSuccessful);

    if (refreshSuccessful) {
      return 0;
    } else {
      return -1;
    }
}

int RepositoryInterface::refreshIndividualRemoteSource(string remoteSourceName, std::function<void(unsigned int progress)>* progressCallback)
{
    //cout << "Refreshing source " << remoteSourceName << endl << flush;
    InstallSource* source = this->getRemoteSource(remoteSourceName);
    int result = -1;

    if (source == nullptr) {
        cerr << "refreshIndividualRemoteSource: Remote source '" << remoteSourceName << "' does not exist - skipping!" << endl << flush;
    } else {
        REFRESH_TRACE("refreshIndividualRemoteSource: start '" << remoteSourceName
                      << "' type=" << source->type.c_str()
                      << " host=" << source->source.c_str()
                      << " dir=" << source->directory.c_str());
        result = this->_installMgr->refreshRemoteSource(source);
        REFRESH_TRACE("refreshIndividualRemoteSource: refreshRemoteSource done '" << remoteSourceName << "' result=" << result);
        if (result != 0) {
            cerr << "Failed to refresh source " << remoteSourceName << endl << flush;
        }
    }

    REFRESH_TRACE("refreshIndividualRemoteSource: acquiring update mutex for '" << remoteSourceName << "'");
    remoteSourceUpdateMutex.lock();
    REFRESH_TRACE("refreshIndividualRemoteSource: acquired update mutex for '" << remoteSourceName << "'");
    this->_remoteSourceUpdateCount++;
    unsigned int totalPercent = (unsigned int)calculateIntPercentage<double>(this->_remoteSourceUpdateCount,
                                                                     this->_remoteSourceCount);
    
    if (progressCallback != 0) {
        (*progressCallback)(totalPercent);
    }
    remoteSourceUpdateMutex.unlock();
    REFRESH_TRACE("refreshIndividualRemoteSource: released update mutex for '" << remoteSourceName << "'");

    return result;
}

std::future<int> RepositoryInterface::getRemoteSourceRefreshFuture(string remoteSourceName, std::function<void(unsigned int progress)>* progressCallback)
{
    return std::async(&RepositoryInterface::refreshIndividualRemoteSource, this, remoteSourceName, progressCallback);
}

InstallSource* RepositoryInterface::getRemoteSource(string remoteSourceName)
{
    InstallSourceMap::iterator source = this->_installMgr->sources.find(remoteSourceName.c_str());
    if (source == this->_installMgr->sources.end()) {
        cerr << "getRemoteSource: Could not find remote source '" << remoteSourceName << "'" << endl;
    } else {
        return source->second;
    }

    return 0;
}

int RepositoryInterface::getRepoCount()
{
    int repoCount = 0;

    if (this->_installMgr != 0) {
        for (InstallSourceMap::iterator it = this->_installMgr->sources.begin();
             it != this->_installMgr->sources.end();
             ++it) {

            repoCount++;
        }
    }

    return repoCount;
}

vector<string> RepositoryInterface::getRepoNames()
{
    if (this->getRepoCount() == 0) {
        this->resetMgr();
    }

    vector<string> sourceNames;

    for (InstallSourceMap::iterator it = this->_installMgr->sources.begin();
         it != this->_installMgr->sources.end();
         ++it) {

        string source = string(it->second->caption);

        sourceNames.push_back(source);
    }

    return sourceNames;
}

bool RepositoryInterface::moduleMatchesType(SWModule* module, ModuleType moduleType)
{
    if (moduleType == ModuleType::any) {
        return true;
    }

    if (moduleType == ModuleType::devotional) {
        // SWORD getType() reports Daily Devotional modules as Lexicons / Dictionaries, so match their Category instead.
        const char* category = module->getConfigEntry("Category");
        return category != nullptr && string(category) == "Daily Devotional";
    }

    return string(module->getType()) == RepositoryInterface::getModuleTypeString(moduleType);
}

vector<SWModule*> RepositoryInterface::getAllRepoModules(string repoName, ModuleType moduleType)
{
    vector<SWModule*> modules;
    InstallSource* remoteSource = this->getRemoteSource(repoName);

    if (remoteSource != 0) {
        SWMgr* mgr = remoteSource->getMgr();

        for (ModMap::const_iterator it = mgr->Modules.begin(); it != mgr->Modules.end(); it++) {
            SWModule* currentModule = it->second;

            if (RepositoryInterface::moduleMatchesType(currentModule, moduleType)) {
                modules.push_back(currentModule);
            }
        }
    } else {
      cerr << "getAllRepoModules: Could not find remote source for repository '" << repoName << "'" << endl;
    }

    return modules;
}

SWModule* RepositoryInterface::getRepoModule(string moduleName, string repoName)
{    
    if (repoName == "all") {
        repoName = this->getModuleRepo(moduleName);
    }
    
    vector<SWModule*> modules = this->getAllRepoModules(repoName, ModuleType::any);
    return this->getModuleFromList(modules, moduleName);
}

vector<SWModule*> RepositoryInterface::getRepoModulesByLang(string repoName,
                                                            string languageCode,
                                                            ModuleType moduleType,
                                                            bool headersFilter,
                                                            bool strongsFilter,
                                                            bool hebrewStrongsKeys,
                                                            bool greekStrongsKeys)
{
    vector<SWModule*> allModules = this->getAllRepoModules(repoName, moduleType);
    vector<SWModule*> selectedLanguageModules;

    for (unsigned int i = 0; i < allModules.size(); i++) {
      SWModule* currentModule = allModules[i];

      if (RepositoryInterface::moduleMatchesType(currentModule, moduleType) &&
          (currentModule->getLanguage() == languageCode)) {

        bool hasHeadings = this->_moduleHelper.moduleHasGlobalOption(currentModule, "Headings");
        bool hasStrongs = this->_moduleHelper.moduleHasGlobalOption(currentModule, "Strongs");

        bool hasHebrewStrongsKeys = this->_moduleHelper.moduleHasFeature(currentModule, "HebrewDef");
        bool hasGreekStrongsKeys = this->_moduleHelper.moduleHasFeature(currentModule, "GreekDef");
        
        if (headersFilter && !hasHeadings) {
            continue;
        }

        if (strongsFilter && !hasStrongs) {
            continue;
        }

        if (hebrewStrongsKeys && !hasHebrewStrongsKeys) {
            continue;
        }

        if (greekStrongsKeys && !hasGreekStrongsKeys) {
            continue;
        }

        selectedLanguageModules.push_back(currentModule);
      }
    }

    return selectedLanguageModules;
}

vector<SWModule*> RepositoryInterface::getUpdatedRepoModules(string repoName, bool includeBeta)
{
    vector<string> repoNames = this->getRepoNames();
    vector<SWModule*> updatedModules;
    SWMgr* localMgr = this->_moduleStore.getSwMgr();

    for (size_t i = 0; i < repoNames.size(); i++) {
        string currentRepo = repoNames[i];
        InstallSource* currentRemoteSource = this->getRemoteSource(currentRepo);

        if (currentRepo == "CrossWire Beta" && !includeBeta) {
            // Exclude modules from the beta repository unless explicitly requested.
            continue;
        }

        if (repoName != "all") {
            if (currentRepo != repoName) {
                continue;
            }
        }

        if (currentRemoteSource != 0) {
            SWMgr* remoteMgr = currentRemoteSource->getMgr();
            map<SWModule*, int> moduleStatusMap = this->_installMgr->getModuleStatus(*localMgr, *remoteMgr, false);

            for (auto const& moduleStatus : moduleStatusMap) {
                const unsigned int updateStatus = moduleStatus.second;

                if (updateStatus == static_cast<unsigned int>(InstallMgr::MODSTAT_UPDATED)) {
                    updatedModules.push_back(moduleStatus.first);
                }
            }
        }
    }

    return updatedModules;
}

unsigned int RepositoryInterface::getRepoModuleCount(string repoName, ModuleType moduleType)
{
    vector<SWModule*> allModules = this->getAllRepoModules(repoName, moduleType);
    return (unsigned int)allModules.size();
}

unsigned int RepositoryInterface::getRepoLanguageModuleCount(string repoName, string languageCode, ModuleType moduleType)
{
    vector<SWModule*> allModules = this->getRepoModulesByLang(repoName, languageCode, moduleType);
    return (unsigned int)allModules.size();
}

vector<string> RepositoryInterface::getRepoLanguages(string repoName, ModuleType moduleType)
{
    vector<SWModule*> modules;
    vector<string> languages;

    modules = this->getAllRepoModules(repoName, moduleType);

    for (unsigned int i = 0; i < modules.size(); i++) {
        SWModule* currentModule = modules[i];
        string currentLanguage = string(currentModule->getLanguage());
        
        if (find(languages.begin(), languages.end(), currentLanguage) == languages.end()) {
            // Only add the language if it is not already in the list
            languages.push_back(currentLanguage);
        }
    }

    return languages;
}

SWModule* RepositoryInterface::getModuleFromList(vector<SWModule*>& moduleList, string moduleName)
{
    for (unsigned int i = 0; i < moduleList.size(); i++) {
      SWModule* currentModule = moduleList[i];
      if (currentModule != 0 && currentModule->getName() != 0) {
          string currentModuleName = string(currentModule->getName());
          if (currentModuleName == moduleName) {
              return currentModule;
          }
      } else {
          cerr << "Could not access module at index " << i << endl;
      }
    }

    cerr << "getModuleFromList: Did not find module " << moduleName << " in modulelist!" << endl;

    return 0;
}

string RepositoryInterface::getModuleIdFromLine(string line)
{
    static regex parentheses = regex("[\\[\\]]");
    static regex lineBreaks = regex("[\\r\\n]");

    StringHelper::trim(line);

    string moduleId = "";
    char firstChar = line[0];
    char lastChar = line[line.size() - 1];

    if (firstChar == '[' && lastChar == ']') {
        // Remove parentheses and line breaks from the first line
        // What's left is the module id
        moduleId = regex_replace(line, parentheses, "");
        moduleId = regex_replace(moduleId, lineBreaks, "");
    }

    return moduleId;
}

#ifdef __ANDROID__
string RepositoryInterface::getModuleIdFromFile(string moduleFileName)
{
    string moduleId = "";
    FILE * fp;
    char * line = NULL;
    size_t len = 0;
    ssize_t read_count;

    fp = fopen(moduleFileName.c_str(), "r");

    if (fp != NULL) {
        while ((read_count = getline(&line, &len, fp)) != -1) {
          if (read_count >= 1) {
              string std_line = string(line);
              StringHelper::trim(std_line);
              char firstChar = std_line[0];

              if (firstChar == '[') {
                moduleId = this->getModuleIdFromLine(std_line);
                break;
              }
          }
        }

        fclose(fp);
        if (line) {
            free(line);
        }
    } else {
      cerr << "getModuleIdFromFile: Could not open file " << moduleFileName << " / errno: " << errno << endl;
    }

    return moduleId;
}
#else
string RepositoryInterface::getModuleIdFromFile(string moduleFileName)
{
    string moduleId = "";

    #if _WIN32
      wstring utf16ModuleFileName = this->_fileSystemHelper.convertUtf8StringToUtf16(moduleFileName);
      ifstream moduleFile(utf16ModuleFileName);
    #else
      ifstream moduleFile(moduleFileName);
    #endif

    if (moduleFile.is_open()) {
        string line;

        while (!moduleFile.eof() && !moduleFile.fail()) {
          std::getline(moduleFile, line);

          if (line.size() >= 1) {
            StringHelper::trim(line);
            char firstChar = line[0];

            if (firstChar == '[') {
              moduleId = this->getModuleIdFromLine(line);
              break;
            }
          }
        }
    }

    moduleFile.close();
    return moduleId;
}
#endif

vector<string> RepositoryInterface::getRepoModuleIds(string repoName)
{
    vector<string> moduleIds;
    InstallSource* remoteSource = this->getRemoteSource(repoName);
    FileSystemHelper fs;
    stringstream repoModuleDir;

    if (remoteSource != 0) {
        //cout << remoteSource->localShadow << endl;
        repoModuleDir << remoteSource->localShadow << fs.getPathSeparator() << "mods.d";

        //cout << "getRepoModuleIds: Looking for files in directory " << repoModuleDir.str() << endl;
        vector<string> filesInRepoDir = fs.getFilesInDir(repoModuleDir.str());

        if (filesInRepoDir.size() == 0) {
            cerr << "getRepoModuleIds: Got 0 files in directory " << repoModuleDir.str() << endl;

            return moduleIds;
        }

        for (unsigned int i = 0; i < filesInRepoDir.size(); i++) {
            // Skip files that do not end with .conf
            if (!StringHelper::hasEnding(filesInRepoDir[i], ".conf")) {
                continue;
            }

            stringstream moduleFileName;
            moduleFileName << repoModuleDir.str() << fs.getPathSeparator() << filesInRepoDir[i];
            string currentModuleId = this->getModuleIdFromFile(moduleFileName.str());

            if (currentModuleId != "") {
                moduleIds.push_back(currentModuleId);
            } /* else {
                cerr << "getRepoModuleIds: Could not read module id from file " << moduleFileName.str() << endl;
            } */
        }
    } else {
      cerr << "getRepoModuleIds: Could not find remote source for repository '" << repoName << "'" << endl;
    }

    return moduleIds; 
}

vector<string> RepositoryInterface::getAllRepoModuleIds()
{
    vector<string> repoNames = this->getRepoNames();
    vector<string> allModuleIds;

    for (unsigned int i = 0; i < repoNames.size(); i++) {
        string currentRepo = repoNames[i];

        vector<string> currentRepoModuleIds = this->getRepoModuleIds(currentRepo);
        for (unsigned int j = 0; j < currentRepoModuleIds.size(); j++) {
            allModuleIds.push_back(currentRepoModuleIds[j]);
        }
    }

    return allModuleIds;
}

string RepositoryInterface::getModuleRepo(string moduleName)
{
    vector<string> repositories = this->getRepoNames();

    if (repositories.size() == 0) {
      cerr << "getModuleRepo: Got 0 repository names!" << endl;
      return "";
    }

    for (unsigned int i = 0; i < repositories.size(); i++) {
        string repo = repositories[i];
        vector<string> repoModuleIds = this->getRepoModuleIds(repo);

        if (repoModuleIds.size() == 0) {
          cerr << "getRepoModule: Got 0 repo module ids for repo " << repo << endl;
        }

        for (unsigned int j = 0; j < repoModuleIds.size(); j++) {
            string currentId = repoModuleIds[j];
            if (currentId == moduleName) {
                return repo;
            }
        }
    }

    cerr << "getModuleRepo: Could not find repository for module '" << moduleName << "'" << endl;
    return "";
}

bool RepositoryInterface::isModuleAvailableInRepo(string moduleName, string repoName)
{
    vector<string> moduleIds;
    
    if (repoName == "all") {
        moduleIds = this->getAllRepoModuleIds();
    } else {
        moduleIds = this->getRepoModuleIds(repoName);
    }

    for (unsigned int i = 0; i < moduleIds.size(); i++) {
        if (moduleIds[i] == moduleName) {
            return true;
        }
    }

    return false;
}

void RepositoryInterface::setHttpBridge(std::shared_ptr<HttpBridge> httpBridge)
{
    this->_httpBridge = httpBridge;

    if (this->_installMgr != 0) {
        static_cast<NodeInstallMgr*>(this->_installMgr)->setHttpBridge(httpBridge);
    }
}

sword::InstallMgr* RepositoryInterface::getInstallMgr()
{
    return this->_installMgr;
}
