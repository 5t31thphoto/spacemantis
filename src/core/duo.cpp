#include "duo.h"
namespace core {
static const DuoLink* s_link = nullptr;
void duoLinkSet(const DuoLink* l) { s_link = l; }
const DuoLink* duoLink() { return s_link && s_link->together && s_link->together() ? s_link : nullptr; }
}  // namespace core
