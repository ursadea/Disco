#include "FirewallManager.h"
#include <windows.h>
#include <netfw.h>
#include <oleauto.h>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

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
