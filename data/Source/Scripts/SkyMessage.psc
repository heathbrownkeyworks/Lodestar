Scriptname SkyMessage Hidden
{Lodestar's own version of SkyrimScripting's Papyrus MessageBox script (0BSD).
Keeps the exact script name, function names, parameters, and defaults so mods compiled
against SkyMessage work without Papyrus MessageBox installed. Native functions are
implemented in src/surfaces/message/SkyMessage.cpp.}

Function Delete(Int messageBoxId) Global Native

String Function Show(String bodyText, String button1, String button2 = "", String button3 = "", String button4 = "", String button5 = "", String button6 = "", String button7 = "", String button8 = "", String button9 = "", String button10 = "", Bool getIndex = false, Float waitInterval = 0.1, Float timeoutSeconds = 0.0) Global
    Int messageBoxId = Show_NonBlocking(bodyText, button1, button2, button3, button4, button5, button6, button7, button8, button9, button10)

    If !messageBoxId
        Debug.Trace("[SkyMessage] Failed to open dynamic message box: " + bodyText)
        Return ""
    EndIf

    Bool waiting = true
    Float startWaitTime = Utility.GetCurrentRealTime()
    While waiting && !IsMessageResultAvailable(messageBoxId)
        Float now = Utility.GetCurrentRealTime()
        Float duration = now - startWaitTime
        If timeoutSeconds && duration >= timeoutSeconds
            Debug.Trace("[SkyMessage] Timed out " + bodyText + " [" + button1 + ", " + button2 + ", " + button3 + ", " + button4 + ", " + button5 + ", " + button6 + ", " + button7 + ", " + button8 + ", " + button9 + ", " + button10 + "]")
            waiting = false
        Else
            Utility.WaitMenuMode(waitInterval)
        EndIf
    EndWhile

    If IsMessageResultAvailable(messageBoxId)
        If getIndex
            Return GetResultIndex(messageBoxId)
        Else
            Return GetResultText(messageBoxId)
        EndIf
    Else
        Delete(messageBoxId)
        Return "TIMED_OUT"
    EndIf
EndFunction

String Function ShowArray(String bodyText, String[] buttons, Bool getIndex = false, Float waitInterval = 0.1, Float timeoutSeconds = 0.0) Global
    Int messageBoxId = ShowArray_NonBlocking(bodyText, buttons)

    If !messageBoxId
        Debug.Trace("[SkyMessage] Failed to open dynamic message box: " + bodyText)
        Return ""
    EndIf

    Bool waiting = true
    Float startWaitTime = Utility.GetCurrentRealTime()
    While waiting && !IsMessageResultAvailable(messageBoxId)
        Float now = Utility.GetCurrentRealTime()
        Float duration = now - startWaitTime
        If timeoutSeconds && duration >= timeoutSeconds
            Debug.Trace("[SkyMessage] Timed out " + bodyText + " [" + buttons + "]")
            waiting = false
        Else
            Utility.WaitMenuMode(waitInterval)
        EndIf
    EndWhile

    If IsMessageResultAvailable(messageBoxId)
        If getIndex
            Return GetResultIndex(messageBoxId)
        Else
            Return GetResultText(messageBoxId)
        EndIf
    Else
        Delete(messageBoxId)
        Return "TIMED_OUT"
    EndIf
EndFunction

Int Function Show_NonBlocking(String bodyText, String button1, String button2 = "", String button3 = "", String button4 = "", String button5 = "", String button6 = "", String button7 = "", String button8 = "", String button9 = "", String button10 = "") Global Native

Int Function ShowArray_NonBlocking(String bodyText, String[] buttons) Global Native

String Function GetResultText(Int messageBoxId, Bool deleteResultOnAccess = true) Global Native

Int Function GetResultIndex(Int messageBoxId, Bool deleteResultOnAccess = true) Global Native

Bool Function IsMessageResultAvailable(Int messageBoxId) Global Native
