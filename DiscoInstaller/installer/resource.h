#ifndef DISCO_INSTALLER_RESOURCE_H
#define DISCO_INSTALLER_RESOURCE_H

// IDR_PAYLOAD refers to the compressed zip archive containing all files to be
// installed, embedded into the installer executable at build time.
#define IDR_PAYLOAD 101
#define IDI_APP_ICON 1

// Custom resource type ID: RC uses numeric ID 256, C++ uses MAKEINTRESOURCEW(256)
#ifdef RC_INVOKED
#define PAYLOAD 256
#else
#define PAYLOAD MAKEINTRESOURCEW(256)
#endif

#endif // DISCO_INSTALLER_RESOURCE_H
