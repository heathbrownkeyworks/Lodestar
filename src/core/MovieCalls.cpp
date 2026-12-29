#include "core/MovieCalls.h"

namespace Lodestar::Core::MovieCalls
{
    bool Find(RE::GFxMovieView& a_movie, const char* a_call, Answer& a_answer)
    {
        // What addCallBack keeps: for each of the game's names, [the object, the name of its function].
        RE::GFxValue calls;
        RE::GFxValue entry;
        RE::GFxValue name;
        if ((!a_movie.GetVariable(&calls, "_global.gfx.io.GameDelegate.callBackHash") || !calls.IsObject()) &&
            (!a_movie.GetVariable(&calls, "gfx.io.GameDelegate.callBackHash") || !calls.IsObject())) {
            return false;
        }
        if (!calls.GetMember(a_call, &entry) || !entry.IsArray() || entry.GetArraySize() < 2 || !entry.GetElement(0, &a_answer.on) ||
            !entry.GetElement(1, &name) || !a_answer.on.IsObject() || !name.IsString()) {
            return false;
        }
        a_answer.name = name.GetString();
        return true;
    }

    bool Invoke(RE::GFxMovieView& a_movie, const char* a_call, std::span<const RE::GFxValue> a_arguments)
    {
        Answer answer;
        return Find(a_movie, a_call, answer) &&
               answer.on.Invoke(answer.name.c_str(), nullptr, a_arguments.data(), static_cast<RE::UPInt>(a_arguments.size()));
    }

    bool Tap(RE::GFxMovieView& a_movie, const char* a_call, const char* a_kept, RE::GFxFunctionHandler& a_handler)
    {
        Answer       answer;
        RE::GFxValue own;
        RE::GFxValue standIn;
        if (!Find(a_movie, a_call, answer)) {
            return false;
        }
        if (answer.on.GetMember(a_kept, &own) && !own.IsUndefined()) {
            return true;  // listened to already
        }
        a_movie.CreateFunction(&standIn, &a_handler);
        return answer.on.GetMember(answer.name.c_str(), &own) && !own.IsUndefined() && answer.on.SetMember(a_kept, own) &&
               answer.on.SetMember(answer.name.c_str(), standIn);
    }

    bool Ask(RE::IMenu& a_menu, const char* a_callback, std::span<const RE::GFxValue> a_arguments, RE::GFxFunctionHandler& a_handler)
    {
        // The id the answer comes back under, a name where the movie's own are numbers, and the name of the
        // function that takes it.
        constexpr const char* kId = "LodestarAsk";
        constexpr const char* kTake = "take";

        auto*        movie = a_menu.uiMovie.get();
        RE::GFxValue answers;
        if (!movie || !a_menu.fxDelegate) {
            return false;
        }
        if ((!movie->GetVariable(&answers, "_global.gfx.io.GameDelegate.responseHash") || !answers.IsObject()) &&
            (!movie->GetVariable(&answers, "gfx.io.GameDelegate.responseHash") || !answers.IsObject())) {
            SKSE::log::warn("[movie] {}: the movie has no table of answers (GameDelegate.responseHash) to ask through", a_callback);
            return false;
        }

        // What the movie keeps for each call it waits on: [the object, the name of its function].
        RE::GFxValue on;
        RE::GFxValue take;
        RE::GFxValue who;
        movie->CreateObject(&on);
        movie->CreateFunction(&take, &a_handler);
        movie->CreateArray(&who);
        on.SetMember(kTake, take);
        who.PushBack(on);
        who.PushBack(RE::GFxValue{ kTake });
        answers.SetMember(kId, who);

        std::vector<RE::GFxValue> values{ RE::GFxValue{ kId } };
        values.insert(values.end(), a_arguments.begin(), a_arguments.end());
        a_menu.fxDelegate->Callback(movie, a_callback, values.data(), static_cast<std::uint32_t>(values.size()));
        answers.DeleteMember(kId);  // the movie forgets an id once it is answered; this is for when it was not
        return true;
    }
}
