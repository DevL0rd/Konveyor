#include "plugin/windowmemorystore.h"

namespace Konveyor
{

WindowMemoryStore::WindowMemoryStore()
    : m_file(QStringLiteral("window-memory.json"))
{ }

Layout::WindowMemory WindowMemoryStore::load() const
{
    return Layout::windowMemoryFromJson(m_file.load());
}

void WindowMemoryStore::save(const Layout::WindowMemory &memory) const
{
    m_file.save(Layout::windowMemoryToJson(memory));
}

}
