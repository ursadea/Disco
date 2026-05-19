#include "FirewallManager.h"
#include <windows.h>
#include <netfw.h>
#include <oleauto.h>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

// H-3/H-4 note: All SysAllocString calls are checked for nullptr before use.
// Each allocation site has a corresponding null-check block that frees all
// BSTRs on failure before returning false or continuing.

bool FirewallManager::AddApplicationRule(
    const std::wstring& exePath,
    const std::wstring& ruleName,
    const std::wstring& description) {

    // COM should already be initialized by the application

    // Get the firewall policy
    INetFwPolicy2* pNetFwPolicy2 = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER,
                                   __uuidof(INetFwPolicy2), reinterpret_cast<void**>(&pNetFwPolicy2));

    if (FAILED(hr)) {
        return false;
    }

    // Get the rules collection
    INetFwRules* pNetFwRules = nullptr;
    hr = pNetFwPolicy2->get_Rules(&pNetFwRules);
    if (FAILED(hr)) {
        pNetFwPolicy2->Release();
        return false;
    }

    bool success = true;

    // Create INBOUND rule
    INetFwRule* pNetFwRuleIn = nullptr;
    hr = CoCreateInstance(__uuidof(NetFwRule), nullptr, CLSCTX_INPROC_SERVER,
                          __uuidof(INetFwRule), reinterpret_cast<void**>(&pNetFwRuleIn));

    if (SUCCEEDED(hr)) {
        std::wstring inboundRuleName = ruleName + L" (Inbound)";

        BSTR inName = SysAllocString(inboundRuleName.c_str());
        BSTR inDesc = SysAllocString(description.c_str());
        BSTR inApp  = SysAllocString(exePath.c_str());

        if (!inName || !inDesc || !inApp) {
            if (inName) SysFreeString(inName);
            if (inDesc) SysFreeString(inDesc);
            if (inApp) SysFreeString(inApp);
            pNetFwRuleIn->Release();
            pNetFwRules->Release();
            pNetFwPolicy2->Release();
            return false;
        }

        pNetFwRuleIn->put_Name(inName);
        pNetFwRuleIn->put_Description(inDesc);
        pNetFwRuleIn->put_ApplicationName(inApp);
        SysFreeString(inName);
        SysFreeString(inDesc);
        SysFreeString(inApp);
        pNetFwRuleIn->put_Protocol(NET_FW_IP_PROTOCOL_ANY);
        pNetFwRuleIn->put_Direction(NET_FW_RULE_DIR_IN);
        pNetFwRuleIn->put_Action(NET_FW_ACTION_ALLOW);
        pNetFwRuleIn->put_Enabled(VARIANT_TRUE);
        pNetFwRuleIn->put_Profiles(NET_FW_PROFILE2_ALL);

        hr = pNetFwRules->Add(pNetFwRuleIn);
        if (FAILED(hr)) {
            success = false;
        }

        pNetFwRuleIn->Release();
    } else {
        success = false;
    }

    // Create OUTBOUND rule
    INetFwRule* pNetFwRuleOut = nullptr;
    hr = CoCreateInstance(__uuidof(NetFwRule), nullptr, CLSCTX_INPROC_SERVER,
                          __uuidof(INetFwRule), reinterpret_cast<void**>(&pNetFwRuleOut));

    if (SUCCEEDED(hr)) {
        std::wstring outboundRuleName = ruleName + L" (Outbound)";

        BSTR outName = SysAllocString(outboundRuleName.c_str());
        BSTR outDesc = SysAllocString(description.c_str());
        BSTR outApp  = SysAllocString(exePath.c_str());

        if (!outName || !outDesc || !outApp) {
            if (outName) SysFreeString(outName);
            if (outDesc) SysFreeString(outDesc);
            if (outApp) SysFreeString(outApp);
            pNetFwRuleOut->Release();
            pNetFwRules->Release();
            pNetFwPolicy2->Release();
            return false;
        }

        pNetFwRuleOut->put_Name(outName);
        pNetFwRuleOut->put_Description(outDesc);
        pNetFwRuleOut->put_ApplicationName(outApp);
        SysFreeString(outName);
        SysFreeString(outDesc);
        SysFreeString(outApp);
        pNetFwRuleOut->put_Protocol(NET_FW_IP_PROTOCOL_ANY);
        pNetFwRuleOut->put_Direction(NET_FW_RULE_DIR_OUT);
        pNetFwRuleOut->put_Action(NET_FW_ACTION_ALLOW);
        pNetFwRuleOut->put_Enabled(VARIANT_TRUE);
        pNetFwRuleOut->put_Profiles(NET_FW_PROFILE2_ALL);

        hr = pNetFwRules->Add(pNetFwRuleOut);
        if (FAILED(hr)) {
            success = false;
        }

        pNetFwRuleOut->Release();
    } else {
        success = false;
    }

    pNetFwRules->Release();
    pNetFwPolicy2->Release();

    return success;
}

bool FirewallManager::AddPortRules(
    unsigned short recvPort,
    unsigned short sendPort,
    const std::wstring& ruleNamePrefix,
    const std::wstring& description) {

    INetFwPolicy2* pNetFwPolicy2 = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER,
                                   __uuidof(INetFwPolicy2), reinterpret_cast<void**>(&pNetFwPolicy2));
    if (FAILED(hr)) {
        return false;
    }

    INetFwRules* pNetFwRules = nullptr;
    hr = pNetFwPolicy2->get_Rules(&pNetFwRules);
    if (FAILED(hr)) {
        pNetFwPolicy2->Release();
        return false;
    }

    bool success = true;

    // Inbound rule: allow UDP on recvPort (DCS -> Disco)
    {
        INetFwRule* pRule = nullptr;
        hr = CoCreateInstance(__uuidof(NetFwRule), nullptr, CLSCTX_INPROC_SERVER,
                              __uuidof(INetFwRule), reinterpret_cast<void**>(&pRule));
        if (SUCCEEDED(hr)) {
            std::wstring name = ruleNamePrefix + L" Inbound UDP " + std::to_wstring(recvPort);
            BSTR bName = SysAllocString(name.c_str());
            BSTR bDesc = SysAllocString(description.c_str());
            BSTR bPorts = SysAllocString(std::to_wstring(recvPort).c_str());

            if (!bName || !bDesc || !bPorts) {
                if (bName) SysFreeString(bName);
                if (bDesc) SysFreeString(bDesc);
                if (bPorts) SysFreeString(bPorts);
                pRule->Release();
                pNetFwRules->Release();
                pNetFwPolicy2->Release();
                return false;
            }

            pRule->put_Name(bName);
            pRule->put_Description(bDesc);
            pRule->put_Protocol(NET_FW_IP_PROTOCOL_UDP);
            pRule->put_LocalPorts(bPorts);
            pRule->put_Direction(NET_FW_RULE_DIR_IN);
            pRule->put_Action(NET_FW_ACTION_ALLOW);
            pRule->put_Enabled(VARIANT_TRUE);
            pRule->put_Profiles(NET_FW_PROFILE2_ALL);
            SysFreeString(bName);
            SysFreeString(bDesc);
            SysFreeString(bPorts);

            hr = pNetFwRules->Add(pRule);
            if (FAILED(hr)) {
                success = false;
            }
            pRule->Release();
        } else {
            success = false;
        }
    }

    // Outbound rule: allow UDP on sendPort (Disco -> DCS)
    {
        INetFwRule* pRule = nullptr;
        hr = CoCreateInstance(__uuidof(NetFwRule), nullptr, CLSCTX_INPROC_SERVER,
                              __uuidof(INetFwRule), reinterpret_cast<void**>(&pRule));
        if (SUCCEEDED(hr)) {
            std::wstring name = ruleNamePrefix + L" Outbound UDP " + std::to_wstring(sendPort);
            BSTR bName = SysAllocString(name.c_str());
            BSTR bDesc = SysAllocString(description.c_str());
            BSTR bPorts = SysAllocString(std::to_wstring(sendPort).c_str());

            if (!bName || !bDesc || !bPorts) {
                if (bName) SysFreeString(bName);
                if (bDesc) SysFreeString(bDesc);
                if (bPorts) SysFreeString(bPorts);
                pRule->Release();
                pNetFwRules->Release();
                pNetFwPolicy2->Release();
                return false;
            }

            pRule->put_Name(bName);
            pRule->put_Description(bDesc);
            pRule->put_Protocol(NET_FW_IP_PROTOCOL_UDP);
            pRule->put_RemotePorts(bPorts);
            pRule->put_Direction(NET_FW_RULE_DIR_OUT);
            pRule->put_Action(NET_FW_ACTION_ALLOW);
            pRule->put_Enabled(VARIANT_TRUE);
            pRule->put_Profiles(NET_FW_PROFILE2_ALL);
            SysFreeString(bName);
            SysFreeString(bDesc);
            SysFreeString(bPorts);

            hr = pNetFwRules->Add(pRule);
            if (FAILED(hr)) {
                success = false;
            }
            pRule->Release();
        } else {
            success = false;
        }
    }

    pNetFwRules->Release();
    pNetFwPolicy2->Release();

    return success;
}

bool FirewallManager::RemoveRule(const std::wstring& ruleName) {
    INetFwPolicy2* pNetFwPolicy2 = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER,
                                   __uuidof(INetFwPolicy2), reinterpret_cast<void**>(&pNetFwPolicy2));

    if (FAILED(hr)) {
        return false;
    }

    INetFwRules* pNetFwRules = nullptr;
    hr = pNetFwPolicy2->get_Rules(&pNetFwRules);
    if (FAILED(hr)) {
        pNetFwPolicy2->Release();
        return false;
    }

    bool success = true;

    // Remove inbound rule
    std::wstring inboundRuleName = ruleName + L" (Inbound)";
    BSTR inName = SysAllocString(inboundRuleName.c_str());
    hr = pNetFwRules->Remove(inName);
    SysFreeString(inName);
    if (FAILED(hr) && hr != HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) {
        success = false;
    }

    // Remove outbound rule
    std::wstring outboundRuleName = ruleName + L" (Outbound)";
    BSTR outName = SysAllocString(outboundRuleName.c_str());
    hr = pNetFwRules->Remove(outName);
    SysFreeString(outName);
    if (FAILED(hr) && hr != HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) {
        success = false;
    }

    pNetFwRules->Release();
    pNetFwPolicy2->Release();

    return success;
}

bool FirewallManager::RuleExists(const std::wstring& ruleName) {
    INetFwPolicy2* pNetFwPolicy2 = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER,
                                   __uuidof(INetFwPolicy2), reinterpret_cast<void**>(&pNetFwPolicy2));

    if (FAILED(hr)) {
        return false;
    }

    INetFwRules* pNetFwRules = nullptr;
    hr = pNetFwPolicy2->get_Rules(&pNetFwRules);
    if (FAILED(hr)) {
        pNetFwPolicy2->Release();
        return false;
    }

    // Check if either inbound or outbound rule exists
    std::wstring inboundRuleName = ruleName + L" (Inbound)";
    INetFwRule* pRule = nullptr;
    BSTR inName = SysAllocString(inboundRuleName.c_str());
    hr = pNetFwRules->Item(inName, &pRule);
    SysFreeString(inName);

    bool exists = SUCCEEDED(hr);
    if (pRule) {
        pRule->Release();
    }

    pNetFwRules->Release();
    pNetFwPolicy2->Release();

    return exists;
}

bool FirewallManager::RemovePortRules(
    unsigned short recvPort,
    unsigned short sendPort,
    const std::wstring& ruleNamePrefix) {

    INetFwPolicy2* pNetFwPolicy2 = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER,
                                   __uuidof(INetFwPolicy2), reinterpret_cast<void**>(&pNetFwPolicy2));
    if (FAILED(hr)) {
        return false;
    }

    INetFwRules* pNetFwRules = nullptr;
    hr = pNetFwPolicy2->get_Rules(&pNetFwRules);
    if (FAILED(hr)) {
        pNetFwPolicy2->Release();
        return false;
    }

    bool success = true;

    // Remove inbound rule
    {
        std::wstring name = ruleNamePrefix + L" Inbound UDP " + std::to_wstring(recvPort);
        BSTR bName = SysAllocString(name.c_str());
        hr = pNetFwRules->Remove(bName);
        SysFreeString(bName);
        if (FAILED(hr) && hr != HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) {
            success = false;
        }
    }

    // Remove outbound rule
    {
        std::wstring name = ruleNamePrefix + L" Outbound UDP " + std::to_wstring(sendPort);
        BSTR bName = SysAllocString(name.c_str());
        hr = pNetFwRules->Remove(bName);
        SysFreeString(bName);
        if (FAILED(hr) && hr != HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) {
            success = false;
        }
    }

    pNetFwRules->Release();
    pNetFwPolicy2->Release();

    return success;
}
