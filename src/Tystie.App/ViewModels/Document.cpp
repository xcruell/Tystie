#include "pch.h"
#include "ViewModels/Document.h"

namespace tystie
{

bool Document::HasUnsavedChanges() const
{
    return isFormatChanged || editor->IsModified();
}

bool Document::IsUntouched() const
{
    return path.empty() && !HasUnsavedChanges() && editor->IsEmpty();
}

} // namespace tystie
