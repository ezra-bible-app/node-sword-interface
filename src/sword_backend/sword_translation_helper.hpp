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

#ifndef _SWORD_TRANSLATION_HELPER
#define _SWORD_TRANSLATION_HELPER

#include <string>
#include <sstream>
#include <mutex>
#include <set>

#include <localemgr.h>
#include <swlocale.h>
#include <swkey.h>
#include <versekey.h>
#include <swmodule.h>

class SwordTranslationHelper
{
public:
    /*
     * SWORD's LocaleMgr::setSystemLocaleMgr() deletes the previously installed manager (and with it all
     * SWLocale objects), while SWKey caches raw SWLocale pointers (per key and in a static cache).
     * Replacing the manager therefore leaves dangling pointers behind. To avoid this, a single
     * process-wide manager is installed once and never replaced. Further locale directories are merged
     * into that manager, which keeps all existing SWLocale objects alive.
     * The manager is owned by SWORD (systemLocaleMgr) and lives until process exit.
     */
    SwordTranslationHelper(std::string localeDir) {
        static std::mutex initMutex;
        static std::set<std::string> loadedDirs;
        static sword::LocaleMgr* sharedMgr = 0;

        std::lock_guard<std::mutex> lock(initMutex);

        if (sharedMgr == 0) {
            sharedMgr = new sword::LocaleMgr(localeDir.c_str());
            sword::LocaleMgr::setSystemLocaleMgr(sharedMgr);
            loadedDirs.insert(localeDir);
        } else if (loadedDirs.insert(localeDir).second) {
            sharedMgr->loadConfigDir(localeDir.c_str());
        }

        this->_localeMgr = sharedMgr;
    }

    virtual ~SwordTranslationHelper() {}

    inline std::string getSwordTranslation(std::string originalString, std::string localeCode)
    {
        std::string translation = std::string(this->_localeMgr->translate(originalString.c_str(), localeCode.c_str()));
        return translation;
    }

    inline std::string getBookAbbreviation(sword::SWModule* module, std::string book, std::string localeCode) {
        sword::VerseKey *vk = (sword::VerseKey *)module->getKey();
        vk->setLocale(localeCode.c_str());
        vk->setText(book.c_str());
        std::string translatedAbbreviation = vk->getBookAbbrev();

        return translatedAbbreviation;
    }

private:
    sword::LocaleMgr* _localeMgr = 0;
};


#endif // _SWORD_TRANSLATION_HELPER