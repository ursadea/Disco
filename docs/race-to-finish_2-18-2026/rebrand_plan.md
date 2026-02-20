Renaming the project to "Disco" is a smart move. It’s distinct, short, and moves you away from any "Disco" trademark issues while maintaining a cool, retro-aviator vibe (like a disco ball in a cockpit).



Since you are 65% complete, you should do a Deep Rebrand. Leaving old "Disco" names in folders or namespaces will lead to "Technical Debt" and confusion later.



Here is your 5-Phase Step-by-Step Rebrand Plan.

Phase 1: Git \& Repository Management



Do not create a new repository. You want to keep your commit history. GitHub makes renaming easy.



&nbsp;   Commit \& Push: Ensure your current main branch is clean and pushed to GitHub.



&nbsp;   Rename GitHub Repo: \* Go to GitHub Settings -> General.



&nbsp;       Change Repository Name to DiscoVCS or Disco-DCS.



&nbsp;   Update Local Remotes:



&nbsp;       Open terminal in your project root:



&nbsp;       git remote set-url origin https://github.com/YOUR\_USERNAME/DiscoVCS.git



&nbsp;   Create a Rebrand Branch:



&nbsp;       git checkout -b feature/rebrand-to-disco



Phase 2: Directory \& File Structure



Renaming folders ensures that your include paths and IDE project view look professional.



&nbsp;   Root Folder: Rename your local project folder from JesterVoiceCommandSystem to Disco.



&nbsp;   Source Directories:



&nbsp;       Rename src/jve to src/disco.



&nbsp;       Rename include/jve to include/disco.



&nbsp;   Specific Files: \* Rename jester\_tts.h/cpp to disco\_tts.h/cpp.



&nbsp;       Rename JesterVoiceCommandSystem.exe (output name) to Disco.exe.



&nbsp;   Documentation Files:



&nbsp;       JVCS\_FINAL\_FUNCTIONALITY\_GUIDE.md → DISCO\_FUNCTIONALITY\_GUIDE.md



&nbsp;       00\_IMPLEMENTATION\_ROADMAP.md → Keep name, but update contents.



Phase 3: Build System \& Codebase (The "Refactor")



This is where the heavy lifting happens. Use Visual Studio’s "Find and Replace in Solution" (Ctrl+Shift+H).



&nbsp;   CMakeLists.txt:



&nbsp;       Update project(JVCS) to project(Disco).



&nbsp;       Update include directories: include/jve → include/disco.



&nbsp;       Update executable name: add\_executable(Disco ...)



&nbsp;   Namespaces:



&nbsp;       Find: namespace jve → Replace: namespace disco.



&nbsp;       Find: jve:: → Replace: disco::.



&nbsp;   Class Names:



&nbsp;       JesterTTS → DiscoTTS



&nbsp;       JesterVoiceEngine → DiscoEngine



&nbsp;   String Literals (The "User-Facing" Name):



&nbsp;       Find: "Disco" → Replace: "Disco".



&nbsp;       Find: "Disco Flight Assistant" → Replace: "Disco Flight Assistant".



&nbsp;   Nuklear UI:



&nbsp;       Update the window title: nk\_begin(ctx, "Disco Control Panel", ...)



Phase 4: Documentation Update



Your documentation is the "brain" for your AI assistant and your own reference. It must be consistent.



&nbsp;   Search \& Replace in .md files:



&nbsp;       Global replace JVCS with Disco.



&nbsp;       Global replace Jester with Disco.



&nbsp;   Update "The Personality":



&nbsp;       In your DISCO\_FUNCTIONALITY\_GUIDE.md, update the persona. Instead of "Jester," describe "Disco" as the voice. (e.g., "Disco is a high-performance WSO AI...").



Phase 5: DCS-BIOS \& Data Paths



If your code looks for files in specific folders, these must be updated.



&nbsp;   Data Folder: If your app looks for C:/Users/Name/AppData/Local/JVE, change it to .../Disco.



&nbsp;   DCS-BIOS Identification: \* DCS-BIOS doesn't care about your app's name, but if you have a custom Export.lua comment that identifies your script, change it:



&nbsp;       -- \[Disco VCS Integration Start]



&nbsp;   JSON Configs:



&nbsp;       If your CommandDefinitions.json has a field like "persona": "Disco", change it to "persona": "disco".



💡 Answers to your specific questions:



&nbsp;   Should directories be renamed? Yes. It prevents "ghosts" in your pathing (e.g., #include "jve/jester.h" in a project called Disco is confusing).



&nbsp;   Should I change the name on GitHub? Yes. It takes 10 seconds in settings and keeps the URL professional.



&nbsp;   Create a new local repo? No. Just rename the folder and update the git remote URL. Git tracks content, not folder names.



&nbsp;   Change all documentation? Yes. Especially if you plan to share this or use LLMs to help you code; the LLM needs to know the project is "Disco" to give you relevant code snippets.



Next Step for you:



After you finish the "Find and Replace," try to compile immediately. You will likely get a few "File not found" errors in CMake. Fix those one by one, and within 30 minutes, the project will be fully "Disco."

