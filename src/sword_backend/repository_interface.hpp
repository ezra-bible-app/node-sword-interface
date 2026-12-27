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

#ifndef _REPOSITORY_INTERFACE
#define _REPOSITORY_INTERFACE

#include <vector>
#include <string>
#include <map>
#include <future>
#include <memory>

#include "common_defs.hpp"
#include "file_system_helper.hpp"
#include "module_helper.hpp"
#include "sword_status_reporter.hpp"
#include "http_bridge.hpp"
#include "installmgr.h"

namespace sword {
    class InstallSource;
    class SWModule;
    class SWMGr;
};

class ModuleHelper;

class RepositoryInterface {
public:
    RepositoryInterface(SwordStatusReporter& statusReporter,
                        ModuleHelper& moduleHelper,
                        ModuleStore& moduleStore,
                        std::string customHomeDir="",
                        long timeoutMillis=20000);

    virtual ~RepositoryInterface(){}

    void resetMgr();

    /** Sets the bridge used for HTTP(S) transfers; without an available bridge SWORD's default transport is used. */
    void setHttpBridge(std::shared_ptr<HttpBridge> httpBridge);

    int refreshRepositoryConfig();
    int refreshRemoteSources(bool force=false, std::map<std::string, bool>* repoUpdateStatus=0, std::function<void(unsigned int progress)>* progressCallback=0);
    int refreshIndividualRemoteSource(std::string remoteSourceName, std::function<void(unsigned int progress)>* progressCallback=0);

    std::vector<std::string> getRepoNames();
    sword::SWModule* getRepoModule(std::string moduleName, std::string repoName="all");
    std::vector<sword::SWModule*> getAllRepoModules(std::string repoName, ModuleType moduleType=ModuleType::bible);
    std::vector<sword::SWModule*> getRepoModulesByLang(std::string repoName,  
                                                       std::string languageCode,
                                                       ModuleType moduleType=ModuleType::bible,
                                                       bool headersFilter=false,
                                                       bool strongsFilter=false,
                                                       bool hebrewStrongsKeys=false,
                                                       bool greekStrongsKeys=false);
    std::vector<sword::SWModule*> getUpdatedRepoModules(std::string repoName="all", bool includeBeta=false);
    unsigned int getRepoModuleCount(std::string repoName, ModuleType moduleType=ModuleType::bible);
    std::vector<std::string> getRepoLanguages(std::string repoName, ModuleType moduleType=ModuleType::bible);
    unsigned int getRepoLanguageModuleCount(std::string repoName, std::string languageCode, ModuleType moduleType=ModuleType::bible);
    static bool moduleMatchesType(sword::SWModule* module, ModuleType moduleType);
    bool isModuleAvailableInRepo(std::string moduleName, std::string repoName="all");
    std::string getModuleRepo(std::string moduleName);
    sword::InstallSource* getRemoteSource(std::string remoteSourceName);

    sword::InstallMgr* getInstallMgr();
    
    SwordStatusReporter& getStatusReporter() {
        return this->_statusReporter;
    }

    static std::string getModuleTypeString(ModuleType moduleType)
    {
        std::string moduleTypeFilter = "";

        switch (moduleType) {
            case ModuleType::bible:
                moduleTypeFilter = "Biblical Texts";
                break;
            case ModuleType::dict:
                moduleTypeFilter = "Lexicons / Dictionaries";
                break;
            case ModuleType::commentary:
                moduleTypeFilter = "Commentaries";
                break;
            case ModuleType::devotional:
                moduleTypeFilter = "Daily Devotional";
                break;
            case ModuleType::images:
                moduleTypeFilter = "Images";
                break;
            case ModuleType::maps:
                moduleTypeFilter = "Maps";
                break;
            default:
                moduleTypeFilter = "ANY";
        }

        return moduleTypeFilter;
    }

private:
    std::future<int> getRemoteSourceRefreshFuture(std::string remoteSourceName, std::function<void(unsigned int progress)>* progressCallback=0);

    int getRepoCount();
    std::vector<std::string> getRepoModuleIds(std::string repoName);
    std::vector<std::string> getAllRepoModuleIds();
    std::string getModuleIdFromLine(std::string line);
    std::string getModuleIdFromFile(std::string moduleFileName);
    sword::SWModule* getModuleFromList(std::vector<sword::SWModule*>& moduleList, std::string moduleName);

    unsigned int _remoteSourceCount = 0;
    unsigned int _remoteSourceUpdateCount = 0;
    sword::InstallMgr* _installMgr = 0;
    std::shared_ptr<HttpBridge> _httpBridge;
    SwordStatusReporter& _statusReporter;
    FileSystemHelper _fileSystemHelper;
    ModuleHelper& _moduleHelper;
    ModuleStore& _moduleStore;
    long _timeoutMillis = 20000;
};

#endif // _REPOSITORY_INTERFACE