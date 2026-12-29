#pragma once

#include "core/Settings.h"

namespace Lodestar::Core
{
    // Every plain value (text, number, yes or no) of an object the game hands a movie.
    [[nodiscard]] inline Json Plain(const RE::GFxValue& a_object)
    {
        Json plain = Json::object();
        if (a_object.IsObject()) {
            a_object.VisitMembers([&plain](const char* a_name, const RE::GFxValue& a_value) {
                if (a_value.IsString()) {
                    plain[a_name] = a_value.GetString();
                } else if (a_value.IsNumber()) {
                    plain[a_name] = a_value.GetNumber();
                } else if (a_value.IsBool()) {
                    plain[a_name] = a_value.GetBool();
                }
            });
        }
        return plain;
    }
}
