/**
 * dialog_loader.cpp — reads how many lines each dialog has
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "../data/xml_tree.hpp"
#include "../match/pong_ui_data.hpp"

extern void rage_debugLog(const void* fmt, ...);            // @ 0x8240E6D0, no-op in the shipped game
extern "C" void* rage_strDuplicate(const char* str);        // @ 0x820C29E0
extern "C" void rage_free(void* ptr);                       // @ 0x820C00C0
extern void CopyLocalizedText(const char* key, char* out, uint32_t outSize);    // @ 0x82228990

// Asset path stack: folder names of 0x80 bytes each, then the current depth.
struct fiAssetManager {
    char m_folders[12][0x80];
    int32_t m_folderDepth;          // +0x600
};
extern fiAssetManager g_assetManager;                                               // @ 0x825D0080
extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder); // @ 0x822E2E60

extern void* lbl_8203A928[];        // @ 0x8203A928  vtable of rage::xmlTree
extern void* g_pOptionsData;        // @ 0x8271A364  options object

namespace {

const int kDialogIdLimit = 210;
const uint32_t kDialogDataTypeId = 0x825C2BCC;

struct OptionsView {
    uint8_t m_unk00[0x34];
    int32_t m_language;             // +0x34
};

// The dialog queue, object at *0x8271A33C. Only the table filled in here.
struct DialogQueueView {
    uint8_t m_unk00[0x18];
    int32_t m_lineCounts[kDialogIdLimit];   // +0x18  by dialog id; 0 is not a valid id
};
static_assert(offsetof(DialogQueueView, m_lineCounts) == 0x18, "dialog queue layout");

// Pointer table at 0x825C2D04. More entries follow; whether they belong to it
// has not been checked.
const char* const kLanguageCodes[] = {"en", "es", "fr", "de", "it", "pt", "jp", "ch", "ko", "no"};

}  // namespace

/** @ 0x822EC770 | size: 0x88 — creates the object for a "Dialog" element. */
xmlDataNode* CreateDialogData() {
    dialogData* const dialog = new dialogData;
    dialog->m_id = -1;
    dialog->m_lineCount = 0;
    return dialog;
}

/**
 * LoadDialogData @ 0x822EC960 | size: 0x22C
 *
 * Reads $/tune/dialogs/dialogs_<language> into the line count table of the
 * dialog queue and reports every dialog that has no lines.
 */
void LoadDialogData(void* dialogQueue) {
    DialogQueueView* const queue = static_cast<DialogQueueView*>(dialogQueue);
    rage_debugLog("Loading dialog data...");

    XmlTree tree = {lbl_8203A928, nullptr, nullptr, 0, 0};
    XmlNodeType* const type = xmlTree_AddNodeType(&tree.m_pNodeTypes, 16);
    char* const name = static_cast<char*>(rage_strDuplicate("Dialog"));
    rage_free(type->m_pName);
    type->m_pName = name;
    type->m_pCreate = CreateDialogData;
    type->m_unk08 = nullptr;

    fiAssetManager_PushFolder(&g_assetManager, "$/tune/dialogs");
    char fileName[64];
    snprintf(fileName, sizeof(fileName), "dialogs_%s",
             kLanguageCodes[static_cast<OptionsView*>(g_pOptionsData)->m_language]);
    xmlTree_Load(&tree, fileName, nullptr, 1);
    --g_assetManager.m_folderDepth;

    // As in the original, a file that could not be read is not handled.
    for (xmlDataNode* node = tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(kDialogDataTypeId)) {
            rage_debugLog("unknown node type found in %s: %s", fileName, node->GetName());
            continue;
        }
        const dialogData* const dialog = static_cast<dialogData*>(node);
        if (dialog->m_id >= 1 && dialog->m_id < kDialogIdLimit) {
            queue->m_lineCounts[dialog->m_id] = dialog->m_lineCount;
        }
    }

    for (int id = 1; id < kDialogIdLimit; ++id) {
        if (queue->m_lineCounts[id] <= 0) {
            char key[16];
            char text[1024];
            snprintf(key, sizeof(key), "dialog_%d", id);
            CopyLocalizedText(key, text, sizeof(text));
            rage_debugLog("Invalid line count %d, for dialog %d [%s]", queue->m_lineCounts[id], id, text);
        }
    }

    rage_debugLog("Dialog data load done...");
    xmlTree_Destroy(&tree);
}
