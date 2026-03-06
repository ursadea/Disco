# Disco Flight Assistant - Installer Task Outline

**Purpose:** Complete task outline for creating a Windows installer for Disco Flight Assistant  
**Scope:** Installation, update, uninstallation, and DCS integration  
**Target:** Windows 10/11 users with DCS World installed

---

## 1. Pre-Installation Phase

### 1.1 System Requirements Check
- Verify Windows version compatibility (minimum supported version)
- Check available disk space (calculate required space for full installation)
- Verify administrator privileges for installation
- Check for required Windows components (e.g., Visual C++ Redistributables)
- Detect system architecture (x64 vs x86) for appropriate binary selection

### 1.2 Existing Installation Detection
- Search Windows Registry for previous Disco installation
- Check common installation directories for Disco executable
- Detect installation version if existing installation found
- Determine if this is a fresh install, upgrade, or reinstall
- Check for orphaned registry entries from incomplete previous uninstalls

### 1.3 DCS Installation Detection
- Search for DCS World installation in common locations:
  - `C:\Program Files\Eagle Dynamics\DCS World`
  - `C:\Program Files\Eagle Dynamics\DCS World OpenBeta`
  - Registry entries for DCS installation paths
- Locate user's Saved Games folder:
  - Default: `%USERPROFILE%\Saved Games\DCS` or `DCS.openbeta`
  - Check for multiple DCS instances (stable, beta, server)
  - Handle relocated Saved Games folders (non-default Windows locations)
- Verify write permissions to Saved Games folder
- Warn user if DCS installation not detected (optional installation path)

### 1.4 Conflict Detection
- Check for other voice assistant applications (SRS, VAICOM, etc.)
- Detect existing export.lua modifications
- Identify potential port conflicts (UDP ports used by Disco)
- Check for file locks on target installation directory

---

## 2. User Configuration Phase

### 2.1 Installation Location Selection
- Present default installation path: `C:\Program Files\Disco Flight Assistant`
- Provide "Browse" option for custom installation directory
- Validate selected path:
  - Sufficient disk space
  - Write permissions
  - Not a system-protected directory
  - Not inside DCS installation directory (warn if attempted)
- Display total required disk space
- Remember custom path in case installation needs to restart

### 2.2 DCS Integration Configuration
- Present detected DCS installation(s) if multiple found
- Allow user to select which DCS instance(s) to integrate with
- Option to skip DCS integration (for testing/standalone scenarios)
- Display Saved Games folder path for user confirmation
- Option to manually specify Saved Games folder if auto-detection fails

### 2.3 Installation Options
- Component selection:
  - Core application (required)
  - Voice engine components (required)
  - Documentation and examples (optional)
  - Developer tools and debugging utilities (optional)
- Shortcut creation options:
  - Desktop shortcut
  - Start Menu folder
  - Quick Launch icon
- File association options (if applicable for config files)

### 2.4 Pre-Installation Summary
- Display installation summary:
  - Installation directory
  - DCS integration path(s)
  - Selected components
  - Total disk space required
  - Detected existing installations (if any)
- Final confirmation before proceeding

---

## 3. File Installation Phase

### 3.1 Backup Existing Installation (if upgrade)
- Create backup directory with timestamp
- Copy existing configuration files
- Backup user data and preferences
- Save custom aircraft/checklist definitions
- Log backup location for potential rollback

### 3.2 Core Application Installation
- Create installation directory structure:
  - `/bin` - Executables
  - `/lib` - Libraries and DLLs
  - `/data` - Application data files
  - `/config` - Configuration templates
  - `/docs` - Documentation
  - `/logs` - Runtime logs directory
- Copy Disco executable to `/bin`
- Install all required DLLs and libraries:
  - wxWidgets DLLs
  - Voice engine libraries (ASR/TTS)
  - Audio libraries (miniaudio, etc.)
  - Any other runtime dependencies
- Set appropriate file permissions

### 3.3 Data Files Installation
- Install application data:
  - Intent definitions (`data/intents/*.json`)
  - Pattern files (`data/patterns/*.json`)
  - Command tables (`data/*_CommandTable.json`)
  - Checklist definitions (`data/checklists/*.json`)
  - Sequence definitions (`data/sequences/*.json`)
- Install voice recognition models/data (if not bundled in voice engine)
- Install documentation files

### 3.4 Configuration Files Installation
- Create default configuration file from template
- Migrate settings from previous installation (if upgrade)
- Set default audio device configurations
- Initialize logging configuration
- Create user-writable config directory if needed

### 3.5 Dependency Installation
- Check for Visual C++ Redistributable requirements
- Install or verify .NET Framework version (if required)
- Install other required runtime components
- Verify all dependencies are satisfied before proceeding

---

## 4. DCS Integration Phase

### 4.1 Export.lua Location and Analysis
- Navigate to detected Saved Games\DCS folder
- Check for existence of `Scripts\Export.lua` file
- If file exists:
  - Read and parse existing content
  - Detect existing export script entries (SRS, TrackIR, etc.)
  - Identify Disco entry (if reinstalling/upgrading)
  - Validate file is writable
- If file doesn't exist:
  - Prepare to create new file
  - Ensure `Scripts\` directory exists

### 4.2 Disco Export Script Preparation
- Locate Disco's export script in installation files
- Prepare export script entry with correct installation path
- Generate proper Lua code for integration:
  - Path to Disco's export handler
  - Required initialization code
  - Proper error handling
  - Version/identification comments

### 4.3 Export.lua Modification Strategy

#### If export.lua does not exist:
- Create `Scripts\Export.lua` file
- Write Disco export script as sole entry
- Add header comments with creation date

#### If export.lua exists and has no Disco entry:
- Backup original export.lua with timestamp
- Append Disco export entry to existing file
- Preserve existing entries and formatting
- Add comments identifying Disco section
- Validate syntax after modification

#### If export.lua exists with old Disco entry:
- Backup original export.lua
- Remove old Disco entry
- Append new Disco export entry
- Update version comments

### 4.4 Export Script Validation
- Validate Lua syntax of modified export.lua
- Test that file is readable by DCS (permissions check)
- Create rollback point if validation fails
- Log the integration for uninstaller reference

### 4.5 Multiple DCS Instance Handling
- Repeat export.lua integration for each selected DCS instance
- Handle different Saved Games folders (DCS vs DCS.openbeta)
- Track all modified export.lua files for uninstallation

---

## 5. System Integration Phase

### 5.1 Windows Registry Integration
- Create registry entries under `HKEY_LOCAL_MACHINE\Software\Disco Flight Assistant`:
  - Installation path
  - Version number
  - Install date
  - Component list
  - DCS integration paths
- Create uninstaller registry entries under `HKEY_LOCAL_MACHINE\Software\Microsoft\Windows\CurrentVersion\Uninstall\Disco Flight Assistant`:
  - Display name: "Disco Flight Assistant"
  - Display version
  - Publisher information
  - Install location
  - Uninstall command
  - Display icon path
  - Estimated size
  - Install date
  - Help link / Support URL
  - Modify/Repair capabilities (if supported)

### 5.2 Shortcut Creation
- Create Start Menu shortcuts:
  - Application shortcut in `Programs\Disco Flight Assistant\`
  - Documentation shortcut (if installed)
  - Uninstaller shortcut
- Create Desktop shortcut (if user selected)
- Set appropriate icons for all shortcuts
- Configure shortcut properties (working directory, etc.)

### 5.3 File Associations (if applicable)
- Register file associations for Disco configuration files
- Set Disco as handler for custom file types
- Update Windows file association database

### 5.4 Firewall Configuration
- Prompt user to allow Disco through Windows Firewall
- Add firewall rules for UDP communication (DCS export data)
- Configure both inbound and outbound rules as needed

---

## 6. Post-Installation Phase

### 6.1 Installation Verification
- Verify all files copied successfully
- Check registry entries created properly
- Validate DCS integration (export.lua syntax)
- Test write permissions to log directory
- Verify dependencies are accessible

### 6.2 Initial Configuration
- Run first-time setup wizard (optional)
- Detect audio devices and set defaults
- Test voice recognition (optional microphone check)
- Create initial user profile/preferences

### 6.3 Installation Logging
- Generate installation log file with:
  - Complete file list installed
  - Registry entries created
  - DCS integration details
  - Any warnings or errors encountered
  - Installation timestamp
  - User selections/configuration
- Store log in installation directory and Windows temp folder

### 6.4 Installation Completion
- Display success message with:
  - Installation location
  - DCS integration status
  - Next steps (how to launch, configure)
  - Link to documentation
  - Option to launch application immediately
- Offer to view README or quick start guide
- Clean up temporary installation files

---

## 7. Update/Reinstall Scenarios

### 7.1 Update Detection
- Compare installed version with installer version
- Determine update type (minor, major, patch)
- Check if update is compatible with current installation

### 7.2 Update Strategy Selection
- In-place upgrade (preserve settings and data)
- Clean install with migration (recommended for major versions)
- Side-by-side installation (advanced users)

### 7.3 Configuration Migration
- Preserve user configuration files
- Migrate custom checklists and sequences
- Preserve voice profile/training data
- Update configuration format if schema changed
- Maintain backward compatibility where possible

### 7.4 Update-Specific Tasks
- Update only changed files (optimize update speed)
- Update registry entries with new version
- Update DCS export script if protocol changed
- Refresh shortcuts if paths changed
- Update uninstaller information

---

## 8. Uninstallation Phase

### 8.1 Uninstall Initiation
- Launch from Windows "Apps & features" or "Programs and Features"
- Launch from Start Menu uninstaller shortcut
- Verify user intent to uninstall (confirmation dialog)

### 8.2 Uninstall Options
- Complete uninstall (remove everything)
- Keep user data and configuration (for reinstall)
- Remove DCS integration only
- Repair installation (alternative to uninstall)

### 8.3 File Removal
- Read installation log to identify all installed files
- Delete application executables
- Delete libraries and DLLs
- Delete data files
- Option to preserve user-modified configuration files
- Option to preserve custom checklists/sequences
- Remove empty directories (if no user files remain)
- Handle locked files gracefully (schedule deletion on reboot if necessary)

### 8.4 DCS Integration Removal
- Locate all modified export.lua files (from install log)
- For each export.lua:
  - Backup current version
  - Remove Disco export script entry
  - Preserve other export scripts (SRS, TrackIR, etc.)
  - Clean up whitespace/formatting
  - Validate Lua syntax after removal
  - Restore from backup if removal fails
- If Disco was only entry, optionally delete export.lua entirely

### 8.5 Registry Cleanup
- Remove application registry entries:
  - `HKEY_LOCAL_MACHINE\Software\Disco Flight Assistant`
  - `HKEY_CURRENT_USER\Software\Disco Flight Assistant` (if exists)
- Remove uninstaller registry entries:
  - `HKEY_LOCAL_MACHINE\Software\Microsoft\Windows\CurrentVersion\Uninstall\Disco Flight Assistant`
- Clean up any orphaned registry keys

### 8.6 Shortcut Removal
- Delete Desktop shortcut
- Delete Start Menu folder and all shortcuts
- Delete Quick Launch icon
- Remove any file associations

### 8.7 Firewall Rule Removal
- Remove Windows Firewall rules created during installation
- Clean up any other system-level configurations

### 8.8 Uninstallation Verification
- Verify all files removed (check installation directory)
- Verify registry entries cleaned
- Check that DCS export.lua doesn't reference Disco
- Generate uninstallation log

### 8.9 Uninstallation Completion
- Display completion message
- Option to provide feedback (survey link)
- Inform user of any files preserved (if user chose to keep data)
- Clean up uninstaller temporary files
- Optionally remove uninstaller itself

---

## 9. Error Handling and Edge Cases

### 9.1 Installation Errors
- Insufficient disk space → Abort with clear message
- Insufficient permissions → Prompt for admin elevation or abort
- DCS not found → Offer to skip integration or manual configuration
- Export.lua parse error → Backup file, log error, offer manual integration instructions
- File already in use → Identify process, offer to close or retry
- Network/download interruption (if installer downloads components) → Resume capability

### 9.2 DCS Integration Errors
- Cannot locate Saved Games folder → Provide manual path entry
- Export.lua is read-only → Request permission change or manual intervention
- Corrupted export.lua → Backup, recreate from template, log incident
- Multiple DCS versions with conflicts → Let user choose which to integrate

### 9.3 Uninstall Errors
- Files locked during uninstall → Schedule for deletion on reboot
- Registry access denied → Log error, continue with partial cleanup
- Export.lua already modified by user → Warn user, offer to skip DCS cleanup
- Partial previous installation → Clean up as much as possible, log orphaned items

### 9.4 Recovery and Rollback
- Maintain rollback capability during installation
- If installation fails mid-process:
  - Restore backed-up files
  - Remove partially installed files
  - Clean up registry entries
  - Restore original export.lua
  - Log failure reason and state
- Offer to retry installation after resolving issue

---

## 10. Special Considerations

### 10.1 User Account Control (UAC)
- Request elevation at installer launch if needed
- Handle UAC prompt cancellation gracefully
- Minimize UAC prompts (single elevation for entire process)

### 10.2 Antivirus and Security Software
- Sign installer executable (digital signature)
- Prepare documentation for antivirus whitelist procedures
- Handle quarantine scenarios gracefully
- Test with common antivirus software

### 10.3 Portable vs Installed Mode
- Option for portable installation (no registry, no DCS integration)
- Clearly differentiate installed vs portable modes
- Portable mode limitations documented

### 10.4 Multi-User Systems
- Install for all users vs current user only
- Handle user profile-specific configurations
- Shared vs per-user data directory

### 10.5 Localization Considerations
- Detect Windows language/locale
- Provide installer in user's language (if supported)
- Handle non-English Windows paths gracefully
- Support Unicode paths for international users

---

## 11. Installer Technology Options (Reference)

While implementation details are not required, the installer should support:

- Professional installer appearance with branding
- Progress indicators for all phases
- Cancellation capability at appropriate points
- Verbose logging for troubleshooting
- Silent/unattended installation mode (for enterprise deployment)
- Command-line parameters for automation
- Installation integrity verification
- Compression to minimize download size
- Self-extracting capability
- Update checking integration

---

## 12. Testing Requirements Outline

### 12.1 Installation Testing Scenarios
- Fresh installation on clean Windows system
- Installation with existing DCS (various versions)
- Installation with existing export.lua (SRS, TrackIR present)
- Installation to custom directory
- Installation to non-standard Saved Games location
- Installation with insufficient privileges
- Installation with insufficient disk space
- Installation with antivirus active

### 12.2 Update Testing Scenarios
- Update from previous version (in-place)
- Update with custom configuration files
- Update with modified data files
- Update with DCS integration already present

### 12.3 Uninstall Testing Scenarios
- Clean uninstall (complete removal)
- Uninstall preserving user data
- Uninstall with export.lua containing other apps
- Uninstall with locked files
- Uninstall from Control Panel
- Uninstall from Start Menu

### 12.4 Edge Case Testing
- Multiple DCS installations present
- Corrupted previous installation
- Partial uninstall scenarios
- Path with special characters/spaces
- Installation during DCS running
- Concurrent installation attempts

---

## 13. Deliverables Checklist

- [ ] Installer executable (digitally signed)
- [ ] Installation guide / README
- [ ] Uninstallation instructions
- [ ] DCS integration manual (for manual setup if needed)
- [ ] Troubleshooting guide for common installation issues
- [ ] Installer source/project files (for maintenance)
- [ ] Installation log specification
- [ ] Registry schema documentation
- [ ] Update/migration scripts (if needed)

---

**End of Installer Task Outline**