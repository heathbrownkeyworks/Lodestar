#pragma once

// What the game tells a shadowed menu's movie (docs/design/01-surface-map.md, section 6.1). The game calls a
// movie by names of its own ("ShowDialogueText", "RestoreSavedSettings"), and the movie says which of its
// functions answers each (gfx.io.GameDelegate.addCallBack). Those functions may be named anything, so a
// surface listens by the game's names, here.
namespace Lodestar::Core::MovieCalls
{
    // The movie's function that answers one of the game's calls: the object it is called on and its name
    // there.
    struct Answer
    {
        RE::GFxValue on;
        std::string  name;
    };

    // False when the movie has nothing that answers a_call, or answers it some other way.
    [[nodiscard]] bool Find(RE::GFxMovieView& a_movie, const char* a_call, Answer& a_answer);

    // Calls what the movie answers a_call with, as the game would. False when there is nothing to call.
    bool Invoke(RE::GFxMovieView& a_movie, const char* a_call, std::span<const RE::GFxValue> a_arguments = {});

    // Puts a_handler where the movie answers a_call. The movie's own function is kept on the same object
    // under a_kept, for the handler to call first:
    //   a_params.thisPtr->Invoke(a_kept, a_params.retVal, a_params.args, a_params.argCount)
    // Once for each movie: a movie that has a_kept already is left as it is (true). False when the movie has
    // nothing that answers a_call. The thread that has the movie: the one the menu is built on, right after
    // it is built, or the game thread.
    bool Tap(RE::GFxMovieView& a_movie, const char* a_call, const char* a_kept, RE::GFxFunctionHandler& a_handler);

    // Calls one of the game's callbacks that answers, as the movie does with
    // GameDelegate.call(a_callback, a_arguments, scope, "function"): the movie keeps who gets the answer under
    // an id it sends with the call (GameDelegate.responseHash), and the game answers before the call returns.
    // Here a_handler gets the answer, as the arguments of its Call. False when the menu has no movie or the
    // movie keeps its answers some other way: nothing was asked. Whether the game answered is the handler's
    // to tell. a_handler is counted (RE::make_gptr). Game thread.
    bool Ask(RE::IMenu& a_menu, const char* a_callback, std::span<const RE::GFxValue> a_arguments, RE::GFxFunctionHandler& a_handler);
}
