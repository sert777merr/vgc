$files = @(
    @{Name='hook_exe'; Path='hook.exe'},

    @{Name='bootmgfw_efi'; Path='bootmgfw.efi'},
    @{Name='launch_bat'; Path='launch.bat'}
)

$output = @"
#pragma once
#include <vector>
#include <string>
#include <fstream>
#include <Windows.h>

namespace embedded {

"@

foreach ($file in $files) {
    Write-Host "Processing $($file.Path)..."
    $bytes = [System.IO.File]::ReadAllBytes($file.Path)
    $hexArray = ($bytes | ForEach-Object { '0x{0:X2}' -f $_ }) -join ','
    $output += "    inline unsigned char $($file.Name)[] = {$hexArray};`r`n"
    $output += "    inline size_t $($file.Name)_size = $($bytes.Length);`r`n`r`n"
}

$output += @"

    inline std::string GetTempPath() {
        char tempPath[MAX_PATH];
        ::GetTempPathA(MAX_PATH, tempPath);
        return std::string(tempPath) + "temprew\\";
    }

    inline bool ExtractFile(const unsigned char* data, size_t size, const std::string& filename) {
        std::string path = GetTempPath() + filename;
        CreateDirectoryA(GetTempPath().c_str(), NULL);
        std::ofstream file(path, std::ios::binary);
        if (!file) return false;
        file.write(reinterpret_cast<const char*>(data), size);
        file.close();
        return true;
    }

    inline bool ExtractAllFiles() {
        std::string tempDir = GetTempPath();
        CreateDirectoryA(tempDir.c_str(), NULL);
        
        if (!ExtractFile(hook_exe, hook_exe_size, "hook.exe")) return false;

        if (!ExtractFile(bootmgfw_efi, bootmgfw_efi_size, "bootmgfw.efi")) return false;
        if (!ExtractFile(launch_bat, launch_bat_size, "launch.bat")) return false;
        
        return true;
    }
}
"@

[System.IO.File]::WriteAllText('embedded_files.h', $output, [System.Text.Encoding]::UTF8)
Write-Host "embedded_files.h created successfully!"
Write-Host "File size: $((Get-Item 'embedded_files.h').Length) bytes"
