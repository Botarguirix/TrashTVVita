# Compila src/cs (nuestra biblioteca basica + sustituto de XNA) en build/cs/mscorlib.dll, sin ninguna libreria de Microsoft.
$ErrorActionPreference = 'Stop'; $r = Split-Path $PSScriptRoot
Add-Type -Path "$PSHOME\Microsoft.CodeAnalysis.CSharp.dll" -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force "$r\build\cs" | Out-Null
$opt = [Microsoft.CodeAnalysis.CSharp.CSharpCompilationOptions]::new([Microsoft.CodeAnalysis.OutputKind]::DynamicallyLinkedLibrary).WithOptimizationLevel('Release').WithAllowUnsafe($true)
$l = [Microsoft.CodeAnalysis.CSharp.CSharpParseOptions]::Default.WithLanguageVersion('CSharp7_3')
$t = Get-ChildItem "$r\src\cs\*.cs" | ForEach-Object { [Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText([IO.File]::ReadAllText($_.FullName), $l, $_.Name) }
$c = [Microsoft.CodeAnalysis.CSharp.CSharpCompilation]::Create('mscorlib', [Microsoft.CodeAnalysis.SyntaxTree[]]$t, [Microsoft.CodeAnalysis.MetadataReference[]]@(), $opt)
$m = [IO.MemoryStream]::new(); $e = $c.Emit($m)
if (-not $e.Success) { $e.Diagnostics | Where-Object Severity -eq 'Error' | Select-Object -First 40 | ForEach-Object { "$_" }; exit 1 }
[IO.File]::WriteAllBytes("$r\build\cs\mscorlib.dll", $m.ToArray()); 'biblioteca propia lista'
