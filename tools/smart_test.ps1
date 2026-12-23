<#
.SYNOPSIS
    Executor Inteligente de Build e Testes Baseado em Impacto (Test Impact Analysis - TIA) para a Nimbo Engine.
.DESCRIPTION
    Identifica automaticamente quais arquivos foram alterados (via git status / git diff),
    mapeia cada arquivo alterado exatamente para os alvos de teste granulares impactados, compila apenas os binários
    necessários e executa no CTest somente os testes impactados.
.PARAMETER BaseRef
    Referência Git opcional para comparação (ex: "HEAD~1", "main"). Por padrão analisa working tree + staged (ou HEAD~1 se limpo).
.PARAMETER All
    Força a compilação e execução de todos os testes da suíte da engine.
.PARAMETER DryRun
    Apenas exibe quais arquivos foram alterados e quais testes seriam compilados/executados, sem rodar o build.
.PARAMETER Config
    Configuração do CMake/MSBuild (padrão: Debug).
#>
param(
    [string]$BaseRef = "",
    [string[]]$Files = @(),
    [switch]$All = $false,
    [switch]$DryRun = $false,
    [switch]$NoBuild = $false,
    [string]$Config = "Debug"
)

$ErrorActionPreference = "Stop"

$AllTests = @(
    "NimboCorePlatformTests",
    "NimboArchitectureTests",
    "NimboGameplayLocomotionTests",
    "NimboGameplayCombatAndDestructionTests",
    "NimboGameplayHudAndCycleTests",
    "NimboMapTriggerTests",
    "NimboWorldTests",
    "NimboInputTests",
    "NimboScriptingTests",
    "NimboRendererAnimationTests",
    "NimboAiPerceptionAndRngTests",
    "NimboAiSteeringAndTacticalTests",
    "NimboAiBehaviorTreeTests",
    "NimboAiNeuralTests",
    "NimboGameFPSDemoTests"
)

function Get-ChangedFiles {
    param([string]$Ref)
    $files = @()
    if ($Ref -ne "") {
        $files += git diff --name-only $Ref
    } else {
        $statusLines = git status --porcelain
        foreach ($line in $statusLines) {
            if ($line.Length -gt 3) {
                $pathPart = $line.Substring(3).Trim()
                if ($pathPart -match " -> ") {
                    $pathPart = ($pathPart -split " -> ")[1]
                }
                $files += $pathPart.Replace('\', '/')
            }
        }
        if ($files.Count -eq 0) {
            Write-Host "[SMART-TEST] Working tree limpa. Analisando impacto do ultimo commit (HEAD~1..HEAD)..." -ForegroundColor Cyan
            $files += git diff --name-only HEAD~1 HEAD
        }
    }
    return ($files | Select-Object -Unique)
}

function Get-ImpactedTestsForFile {
    param([string]$FilePath)
    $f = $FilePath.Replace('\', '/')

    # 1. Alteração direta em um arquivo de teste específico -> roda aquele teste
    if ($f -match "tests/CorePlatformTests\.cpp") { return @("NimboCorePlatformTests") }
    if ($f -match "tests/ArchitectureTests\.cpp") { return @("NimboArchitectureTests") }
    if ($f -match "tests/WorldTests\.cpp") { return @("NimboWorldTests") }
    if ($f -match "tests/InputTests\.cpp") { return @("NimboInputTests") }
    if ($f -match "tests/ScriptingTests\.cpp") { return @("NimboScriptingTests") }
    if ($f -match "tests/RendererAnimationTests\.cpp") { return @("NimboRendererAnimationTests") }
    if ($f -match "tests/gameplay/MapTriggerTests\.cpp") { return @("NimboMapTriggerTests") }
    if ($f -match "tests/gameplay/GameplayLocomotionTests\.cpp") { return @("NimboGameplayLocomotionTests") }
    if ($f -match "tests/gameplay/GameplayCombatAndDestructionTests\.cpp") { return @("NimboGameplayCombatAndDestructionTests") }
    if ($f -match "tests/gameplay/GameplayHudAndCycleTests\.cpp") { return @("NimboGameplayHudAndCycleTests") }
    if ($f -match "tests/gameplay/GameplayTestMocks\.h") {
        return @("NimboGameplayLocomotionTests", "NimboGameplayCombatAndDestructionTests", "NimboGameplayHudAndCycleTests")
    }
    if ($f -match "tests/ai/AiPerceptionAndRngTests\.cpp") { return @("NimboAiPerceptionAndRngTests") }
    if ($f -match "tests/ai/AiSteeringAndTacticalTests\.cpp") { return @("NimboAiSteeringAndTacticalTests") }
    if ($f -match "tests/ai/AiBehaviorTreeTests\.cpp|tests/ai/assets/") { return @("NimboAiBehaviorTreeTests") }
    if ($f -match "tests/ai/AiNeuralTests\.cpp") { return @("NimboAiNeuralTests") }
    if ($f -match "^demos/GameFPS/") { return @("NimboGameFPSDemoTests") }

    # 2. Subsistema de IA (src/AI)
    if ($f -match "^src/AI/") {
        if ($f -match "neural/") {
            return @("NimboAiNeuralTests", "NimboAiBehaviorTreeTests", "NimboGameplayHudAndCycleTests")
        }
        if ($f -match "BehaviorTree") {
            return @("NimboAiBehaviorTreeTests")
        }
        if ($f -match "Perception\.h|DeterministicRng\.h|Blackboard\.h") {
            return @("NimboAiPerceptionAndRngTests", "NimboAiSteeringAndTacticalTests")
        }
        if ($f -match "SteeringBehaviors\.h|TacticalBotAi\.h|ReaperCombat\.h") {
            return @("NimboAiSteeringAndTacticalTests", "NimboAiBehaviorTreeTests")
        }
        return @("NimboAiPerceptionAndRngTests", "NimboAiSteeringAndTacticalTests", "NimboAiBehaviorTreeTests", "NimboAiNeuralTests")
    }

    # 3. Subsistema de Gameplay (src/Gameplay)
    if ($f -match "^src/Gameplay/") {
        if ($f -match "MapTriggers\.h") {
            return @("NimboMapTriggerTests")
        }
        if ($f -match "DayNightCycle\.h|FpsHudPresenter\.h|FpsTelemetry\.h|FpsInputBridge\.h|FpsWeaponPresenter\.h|FpsProjectilePresenter\.h") {
            return @("NimboGameplayHudAndCycleTests")
        }
        if ($f -match "Destruction\.h|Ballistics\.h|TracerManager\.h|HealthComponent\.h|DebrisManager\.h|BotDefense\.h|FpsWeaponMotion\.h|FpsProjectileController\.h|FpsTargetPresenter\.h") {
            return @("NimboGameplayCombatAndDestructionTests", "NimboGameFPSDemoTests")
        }
        if ($f -match "Traversal\.h|Jump|Flight|Teleport|Ladder|FpsCharacterController\.h|FpsCameraController\.h") {
            return @("NimboGameplayLocomotionTests", "NimboGameFPSDemoTests")
        }
        return @(
            "NimboGameplayLocomotionTests",
            "NimboGameplayCombatAndDestructionTests",
            "NimboGameplayHudAndCycleTests",
            "NimboMapTriggerTests",
            "NimboGameFPSDemoTests"
        )
    }

    # 4. Outros Módulos da Engine
    if ($f -match "^src/Core/|^src/Platform/") {
        return @("NimboCorePlatformTests", "NimboArchitectureTests")
    }
    if ($f -match "^src/Scripting/") {
        return @("NimboScriptingTests")
    }
    if ($f -match "^src/World/") {
        return @("NimboWorldTests", "NimboGameFPSDemoTests")
    }
    if ($f -match "^src/Input/") {
        return @("NimboInputTests", "NimboGameplayHudAndCycleTests")
    }
    if ($f -match "^src/Audio/") {
        return @("NimboArchitectureTests")
    }
    if ($f -match "^src/Persistence/") {
        return @("NimboGameplayHudAndCycleTests", "NimboGameFPSDemoTests")
    }
    if ($f -match "^src/Physics/") {
        return @("NimboGameplayLocomotionTests", "NimboGameplayCombatAndDestructionTests", "NimboGameFPSDemoTests")
    }
    if ($f -match "^src/Renderer/|^src/RendererOgre/") {
        return @("NimboArchitectureTests", "NimboRendererAnimationTests", "NimboGameplayHudAndCycleTests")
    }
    if ($f -match "CMakeLists\.txt$") {
        return $AllTests
    }

    return @()
}

Write-Host "==================================================================" -ForegroundColor Yellow
Write-Host "   NIMBO ENGINE - SMART BUILD & TEST IMPACT RUNNER (TIA)          " -ForegroundColor Yellow
Write-Host "==================================================================" -ForegroundColor Yellow

$selectedTests = @()

if ($All) {
    Write-Host "[SMART-TEST] Modo -All selecionado: selecionando todos os $($AllTests.Count) testes." -ForegroundColor Green
    $selectedTests = $AllTests
} else {
    $changedFiles = if ($Files.Count -gt 0) { $Files } else { Get-ChangedFiles -Ref $BaseRef }
    if ($changedFiles.Count -eq 0) {
        Write-Host "[SMART-TEST] Nenhuma alteracao detectada. Nada precisa ser reexecutado!" -ForegroundColor Green
        exit 0
    }

    Write-Host "[SMART-TEST] Arquivos alterados detectados ($($changedFiles.Count)):" -ForegroundColor Cyan
    foreach ($cf in $changedFiles) {
        $imp = Get-ImpactedTestsForFile -FilePath $cf
        $impStr = if ($imp.Count -gt 0) { $imp -join ", " } else { "(sem impacto em testes)" }
        Write-Host "  * $cf -> $impStr"
        $selectedTests += $imp
    }
    $selectedTests = $selectedTests | Select-Object -Unique
}

if ($selectedTests.Count -eq 0) {
    Write-Host "[SMART-TEST] As alteracoes atuais nao impactam nenhum teste unitario." -ForegroundColor Green
    exit 0
}

Write-Host "`n[SMART-TEST] Testes impactados selecionados ($($selectedTests.Count) de $($AllTests.Count)):" -ForegroundColor Green
foreach ($t in $selectedTests) {
    Write-Host "  -> $t" -ForegroundColor Green
}

if ($DryRun) {
    Write-Host "`n[SMART-TEST] Modo -DryRun finalizado sem compilar." -ForegroundColor Yellow
    exit 0
}

if (-not $NoBuild) {
    Write-Host "`n[1/2] Compilando somente os $($selectedTests.Count) alvos impactados..." -ForegroundColor Cyan
    $buildArgs = @("--build", "build", "--config", $Config, "--parallel", "4", "--target") + $selectedTests
    & cmake @buildArgs
    if ($LASTEXITCODE -ne 0) {
        Write-Error "[SMART-TEST] Falha na compilacao dos alvos impactados!"
        exit $LASTEXITCODE
    }
} else {
    Write-Host "`n[1/2] Compilacao ignorada (-NoBuild)." -ForegroundColor Yellow
}

$regex = "^(" + ($selectedTests -join "|") + ")$"
Write-Host "`n[2/2] Executando somente os testes impactados via CTest ($regex)..." -ForegroundColor Cyan
& ctest --test-dir build -C $Config -R $regex --output-on-failure
if ($LASTEXITCODE -ne 0) {
    Write-Error "[SMART-TEST] Um ou mais testes impactados falharam!"
    exit $LASTEXITCODE
}

Write-Host "`n[SUCESSO] Todos os $($selectedTests.Count) testes impactados passaram com 100% de aprovacao!" -ForegroundColor Green
