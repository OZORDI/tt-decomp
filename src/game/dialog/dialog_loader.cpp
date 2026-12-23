/**
 * dialog_loader.cpp — reads how many lines each dialog has
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdint>
#include <cstdio>

#include "../data/gd_options_data.hpp"
#include "../data/xml_tree.hpp"
#include "dialog_manager.hpp"
#include "../match/pong_ui_data.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/string_table.hpp"

extern void rage_debugLog(const void* fmt, ...);            // @ 0x8240E6D0, no-op in the shipped game
extern void CopyLocalizedText(const char* key, char* out, uint32_t outSize);    // @ 0x82228990

namespace {

const uint32_t kDialogDataTypeId = 0x825C2BCC;

}  // namespace

/** @ 0x822EC770 | size: 0x88 — creates the object for a "Dialog" element. */
xmlNode* CreateDialogData(xmlNode*, XmlTree*, const char*) {
    dialogData* const dialog = new dialogData;
    dialog->m_id = -1;
    dialog->m_lineCount = 0;
    return dialog;
}

/**
 * LoadDialogData @ 0x822EC960 | size: 0x22C
 *
 * Reads $/tune/dialogs/dialogs_<language> into the line count table of the
 * dialog manager and reports every dialog that has no lines.
 */
void LoadDialogData(void* dialogs) {
    dialogManager* const manager = static_cast<dialogManager*>(dialogs);
    rage_debugLog("Loading dialog data...");

    XmlTree tree;
    tree.AddNodeType("Dialog", CreateDialogData);

    fiAssetManager_PushFolder(&g_assetManager, "$/tune/dialogs");
    char fileName[64];
    snprintf(fileName, sizeof(fileName), "dialogs_%s",
             rage::g_languageCodes[g_pOptionsData->m_values.m_language]);
    tree.Load(fileName, 0, 1);
    --g_assetManager.m_folderDepth;

    // As in the original, a file that could not be read is not handled.
    for (xmlNode* node = tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(kDialogDataTypeId)) {
            rage_debugLog("unknown node type found in %s: %s", fileName, node->GetName());
            continue;
        }
        const dialogData* const dialog = static_cast<dialogData*>(node);
        if (dialog->m_id >= 1 && dialog->m_id < dialogManager::kMaxDialogId) {
            manager->m_lineCounts[dialog->m_id] = dialog->m_lineCount;
        }
    }

    for (int id = 1; id < dialogManager::kMaxDialogId; ++id) {
        if (manager->m_lineCounts[id] <= 0) {
            char key[16];
            char text[1024];
            snprintf(key, sizeof(key), "dialog_%d", id);
            CopyLocalizedText(key, text, sizeof(text));
            rage_debugLog("Invalid line count %d, for dialog %d [%s]", manager->m_lineCounts[id], id, text);
        }
    }

    rage_debugLog("Dialog data load done...");
}
