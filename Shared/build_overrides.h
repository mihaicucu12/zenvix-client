// Zenvix: serverul si clientul folosesc net.dll / netc.dll descarcate de install_data,
// care au alt numar de build decat codul nostru. Sarim peste verificarea de versiune
// (varianta oficiala pentru servere de fork, vezi Shared/sdk/version.h).
#define MTASA_SKIP_VERSION_CHECKS
