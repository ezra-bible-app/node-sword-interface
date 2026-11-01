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

#ifndef _NODE_SWORD_INTERFACE
#define _NODE_SWORD_INTERFACE

#include <napi.h>
#include <memory>
#include "napi_http_bridge.hpp"
#include "sword_status_reporter.hpp"
#include "sword_translation_helper.hpp"

class RepositoryInterface;
class ModuleStore;
class ModuleInstaller;
class TextProcessor;
class NapiSwordHelper;
class ModuleHelper;
class DictHelper;
class ModuleSearch;
class ModuleSearchWorker;
enum class ModuleType;

enum class ParamType {
    string,
    number,
    boolean,
    array,
    function
};

class NodeSwordInterface : public Napi::ObjectWrap<NodeSwordInterface> {
public:
    static Napi::Object Init(Napi::Env env, Napi::Object exports);
    NodeSwordInterface(const Napi::CallbackInfo& info);
    virtual ~NodeSwordInterface();

private:
    static Napi::FunctionReference constructor;

    Napi::Value updateRepositoryConfig(const Napi::CallbackInfo& info);
    Napi::Value updateSingleRepositoryConfig(const Napi::CallbackInfo& info);
    Napi::Value repositoryConfigExisting(const Napi::CallbackInfo& info);

    Napi::Value getRepoNames(const Napi::CallbackInfo& info);
    Napi::Value getAllRepoModules(const Napi::CallbackInfo& info);
    Napi::Value getRepoModulesByLang(const Napi::CallbackInfo& info);
    Napi::Value getUpdatedRepoModules(const Napi::CallbackInfo& info);
    Napi::Value getRepoLanguages(const Napi::CallbackInfo& info);
    Napi::Value getRepoModuleCount(const Napi::CallbackInfo& info);
    Napi::Value getRepoModule(const Napi::CallbackInfo& info);

    Napi::Value getRepoLanguageModuleCount(const Napi::CallbackInfo& info);
    Napi::Value getAllLocalModules(const Napi::CallbackInfo& info);
    Napi::Value isModuleInUserDir(const Napi::CallbackInfo& info);

    Napi::Value isModuleAvailableInRepo(const Napi::CallbackInfo& info);
    Napi::Value getModuleDescription(const Napi::CallbackInfo& info);
    Napi::Value getLocalModule(const Napi::CallbackInfo& info);

    Napi::Value enableMarkup(const Napi::CallbackInfo& info);
    Napi::Value disableMarkup(const Napi::CallbackInfo& info);
    Napi::Value enableStrongsWithNbsp(const Napi::CallbackInfo& info);
    
    Napi::Value getRawModuleEntry(const Napi::CallbackInfo& info);
    Napi::Value getReferenceText(const Napi::CallbackInfo& info);
    Napi::Value getChapterText(const Napi::CallbackInfo& info);
    Napi::Value getBookText(const Napi::CallbackInfo& info);
    Napi::Value getBibleText(const Napi::CallbackInfo& info);
    Napi::Value getVersesFromReferences(const Napi::CallbackInfo& info);
    Napi::Value getReferencesFromReferenceRange(const Napi::CallbackInfo& info);
    Napi::Value getBookList(const Napi::CallbackInfo& info);
    Napi::Value getBookChapterCount(const Napi::CallbackInfo& info);
    Napi::Value getChapterVerseCount(const Napi::CallbackInfo& info);
    Napi::Value getBookIntroduction(const Napi::CallbackInfo& info);
    Napi::Value moduleHasBook(const Napi::CallbackInfo& info);
    Napi::Value getDictModuleKeys(const Napi::CallbackInfo& info);

    Napi::Value getModuleSearchResults(const Napi::CallbackInfo& info);
    Napi::Value terminateModuleSearch(const Napi::CallbackInfo& info);
    Napi::Value getStrongsEntry(const Napi::CallbackInfo& info);

    Napi::Value installModule(const Napi::CallbackInfo& info);
    Napi::Value cancelInstallation(const Napi::CallbackInfo& info);
    Napi::Value uninstallModule(const Napi::CallbackInfo& info);
    Napi::Value saveModuleUnlockKey(const Napi::CallbackInfo& info);
    Napi::Value isModuleReadable(const Napi::CallbackInfo& info);
    Napi::Value refreshLocalModules(const Napi::CallbackInfo& info);

    Napi::Value mapVerseReference(const Napi::CallbackInfo& info);

    Napi::Value getSwordTranslation(const Napi::CallbackInfo& info);
    Napi::Value getBookAbbreviation(const Napi::CallbackInfo& info);
    Napi::Value setHttpsHandler(const Napi::CallbackInfo& info);
    Napi::Value getSwordVersion(const Napi::CallbackInfo& info);
    Napi::Value getSwordPath(const Napi::CallbackInfo& info);
    Napi::Value unTarGZ(const Napi::CallbackInfo& info);
    Napi::Value unZip(const Napi::CallbackInfo& info);

    int validateParams(const Napi::CallbackInfo& info, std::vector<ParamType> paramSpec);
    ModuleType getModuleTypeFromString(std::string moduleTypeString);
    bool dirExists(const Napi::CallbackInfo& info, std::string dirName);

    ModuleHelper* _moduleHelper;
    DictHelper* _dictHelper;
    NapiSwordHelper* _napiSwordHelper;
    RepositoryInterface* _repoInterface;
    ModuleStore* _moduleStore;
    ModuleInstaller* _moduleInstaller;
    TextProcessor* _textProcessor;
    ModuleSearch* _moduleSearch;
    SwordTranslationHelper* _swordTranslationHelper;
    SwordStatusReporter _swordStatusReporter;
    ModuleSearchWorker* _currentModuleSearchWorker;
    std::shared_ptr<NapiHttpBridge> _httpBridge;

    std::string customHomeDir;
};

#endif // _NODE_SWORD_INTERFACE

