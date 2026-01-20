# 基于 Ray Marching 的简单光线追踪渲染器

## 项目简介

这是一个基于Ray Marching（光线步进）算法的光线追踪渲染器，用于渲染三种数学分形几何体：Mandelbulb、Mandelbox和Menger Sponge。

程序提供两种渲染模式：
- **实时预览模式**：默认模式，使用Ray Marching快速计算分形表面并用法线着色，支持相机移动和旋转，便于交互探索。
- **离线渲染模式**：基于物理的光线追踪渲染，采用多帧累积渐进式渲染，可得到高质量图像。

启动程序自动进入实时预览模式，选好视角后可切换至离线渲染模式。

## 使用方法

### 运行环境
- OpenGL 4.3+
- Visual Studio 2022

### 编译运行
1. 使用Visual Studio 2022打开项目文件 `cg-homework-rt.sln` 并编译，生成可执行文件。
4. 运行可执行文件，确保所有着色器文件（.vert, .frag, .comp）与可执行文件在同一目录。

### 交互操作

#### 实时预览模式
- **WASD**：前后左右移动
- **空格**：向上移动
- **左Ctrl**：向下移动
- **鼠标移动**：旋转视角（按住Alt键可释放鼠标）
- **P键**：打开控制台，可输入命令调整参数（例如：`power 10`）
- **Enter键**：切换到离线渲染模式
- **ESC键**：退出程序

#### 离线渲染模式
- 自动进行累积渲染，每8帧更新一次显示。
- **P键**：调整参数（调整后会重置累积）
- **ESC键**：退出程序

### 参数调整
可以通过两种方式调整参数：

1. 在程序运行时按P键，在控制台输入命令，格式为`参数名 值`，例如：

```
fractalId 0
power 8
metallic 0.5
roughness 0.2
```

2. 修改配置文件`settings.txt`（每行一个参数，格式同上）。

常用参数：
- `fractalId`：分形类型（0=Mandelbulb, 1=Mandelbox, 2=Menger Sponge）
- `power`：分形幂次（适用于Mandelbulb）
- `maxIter`：最大迭代次数
- `albedo.r/g/b`：材质反光度（基础颜色）
- `metallic`：金属度（0-1）
- `roughness`：粗糙度（0-1）
- `aspectRatio`：屏幕宽高比
- `normalEpsilon`：法线计算精度
- `maxSightDistance`：最大视线距离
- `hitSurfaceEpsilon`：表面命中阈值

## 备注

- 实时模式中，距离分形表面越近，移动速度会自动减慢以避免穿透。
