#pragma once

namespace tystie
{

// Runs work on a background thread. The UI thread gets the result, or the exception, by calling what this
// returns. Everything that is cleaned up on the way belongs to the UI thread.
template <typename Work> auto Attempt(Work work)
{
    using Outcome = decltype(work());
    std::packaged_task<Outcome()> task{std::move(work)};
    std::shared_future<Outcome> outcome = task.get_future().share();
    task();
    return [outcome = std::move(outcome)] { return outcome.get(); };
}

} // namespace tystie
