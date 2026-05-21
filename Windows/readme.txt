If you only want the TBR command to work from a shortcut or command line, follow these instructions.

You might want to substitute "VerseLumen" for "bin" below.

Create a "bin" folder under your user profile folder and update your PATH to incude this new "bin" folder.
You may want to use setup-bin.ps1 available for download from https://github.com/codelife-us/WindowsBin
Unload the cmd.exe or Powershell windows used to run 
    setup-bin.ps1 -Foldername "VerseLumen"
    (or just setup-bin.ps1)(if really using folder actually named bin by default)

Save the tbr.exe, bv.exe, day.exe files from here to the "bin" folder created.

Set current direction to "bin", run the command "tbr setup", and answer the questions. Be sure to say Y to save the .verselumen file in your user profile folder.

-------------------------------------------
For textimagelive.cpp or bvi.cpp on Windows

ImageMagick 7 — needs to be installed on Windows with magick accessible in PATH. Download from imagemagick.org/script/download.php (Windows installer). During install, make sure "Add to system PATH" is checked.
-------------------------------------------

