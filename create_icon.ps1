# 创建简单的 ICO 图标文件
# 运行此脚本生成 icon.ico

Add-Type -AssemblyName System.Drawing

function Create-SimpleIcon {
    param(
        [string]$OutputPath,
        [int]$Size = 32
    )
    
    # 创建位图
    $bitmap = New-Object System.Drawing.Bitmap($Size, $Size)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    
    # 设置抗锯齿
    $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    
    # 背景色 - 深蓝色
    $bgColor = [System.Drawing.Color]::FromArgb(255, 33, 150, 243)
    $graphics.Clear($bgColor)
    
    # 绘制上下箭头
    $pen = New-Object System.Drawing.Pen([System.Drawing.Color]::White, 2)
    
    # 上箭头 (上传)
    $upArrow = @(
        (New-Object System.Drawing.Point(($Size/2), 4)),
        (New-Object System.Drawing.Point(($Size/2 - 6), 12)),
        (New-Object System.Drawing.Point(($Size/2), 4)),
        (New-Object System.Drawing.Point(($Size/2 + 6), 12))
    )
    $graphics.DrawLine($pen, $upArrow[0], $upArrow[1])
    $graphics.DrawLine($pen, $upArrow[2], $upArrow[3])
    $graphics.DrawLine($pen, $Size/2, 4, $Size/2, 14)
    
    # 下箭头 (下载)
    $graphics.DrawLine($pen, $Size/2, 18, $Size/2 - 6, 26)
    $graphics.DrawLine($pen, $Size/2, 18, $Size/2 + 6, 26)
    $graphics.DrawLine($pen, $Size/2, 18, $Size/2, 28)
    
    # 保存为 ICO (简化方式 - 保存为带 .ico 扩展名的图像)
    $icon = [System.Drawing.Icon]::FromHandle($bitmap.GetHicon())
    
    # 使用文件流保存
    $stream = [System.IO.File]::Create($OutputPath)
    $icon.Save($stream)
    $stream.Close()
    
    # 清理
    $graphics.Dispose()
    $bitmap.Dispose()
    $icon.Dispose()
    
    Write-Host "Icon created: $OutputPath"
}

# 生成图标
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$iconPath = Join-Path $scriptDir "src\icon.ico"

Create-SimpleIcon -OutputPath $iconPath -Size 32

Write-Host "Done!"
