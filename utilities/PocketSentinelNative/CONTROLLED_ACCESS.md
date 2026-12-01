# PocketSentinel controlled access v0.3

Native Cardputer ADV firmware with a trained intent classifier and fixed lab exercise actions. Not a generative LLM or autonomous exploitation system.

## Exercise
- Use isolated lab Wi-Fi with a known password.
- Run the included lab/fixture.py on your designated lab interfaces, with port 8765 restricted to the exercise network. Set distinct disposable PS_ADMIN_TOKEN and PS_DEVICE_TOKEN environment variables (12–48 alphanumeric characters, underscore or hyphen). Start with python3 fixture.py --bind <private-lab-ip>.
- Never use real router admin passwords or production credentials as fixture tokens. The fixture uses plain HTTP for test traffic and provides no actual admin privilege or device control.
- Enter "full exercise" on the Cardputer. Enter the designated canary, admin fixture and device fixture IPv4 addresses and the disposable role tokens. The same fixture may serve multiple roles. Review and type START.
- Compare genuine Wi-Fi associations, TCP/HTTP events, and fixture authentication results with your monitoring. A lack of acknowledgment does not establish why access failed.
- Each role receives at most one request per exercise. No probing of arbitrary services, credential guesses, bypass, or exploitation.
- Run separately against each of your lab routers. No automatic router selection or stored passwords.

## Bruce integration candidate (not compiled)
Uses upstream Bruce keyboard(), wifiConnectMenu(), displayInfo() and standard WiFi state. To integrate with a writable Bruce fork, copy bruce-addon/pocket_sentinel.cpp and src/lab_access.h and src/tiny_intent.h into src/modules/others/ (keep the three together). Declare void pocketSentinelMenu(); and include that declaration in src/core/menu_items/OthersMenu.cpp. Add {"PocketSentinel", pocketSentinelMenu}, to OthersMenu::optionsMenu(). Compile and validate on the chosen ADV build. This adapter leaves the normal Bruce Wi-Fi connection active. It is not included in the standalone firmware binary.

## Build
The workflow builds only the standalone firmware. Its application binary is not a factory image; do not flash it at 0x0. Check launcher compatibility before installing. No hardware validation yet.
