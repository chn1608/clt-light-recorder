# PC 串口曲线工具

## 文件

- `serial_plot.html`：单文件绘图工具，Web Serial + Canvas，无第三方库；
- `start_server.bat`：如果浏览器直接打开 HTML 不支持 Web Serial，用它启动本地 HTTP 服务（需要 Python 3）。

## 使用

1. USB-TTL 接线见 [`../docs/wiring_usb_ttl.png`](../docs/wiring_usb_ttl.png)。不同模块的 4 针顺序可能不同，**按丝印 GND/RXD/TXD/VCC 功能名接**。
2. 双击 `serial_plot.html`，用 **Chrome / Edge 89+** 打开。
3. 点“连接串口”，在浏览器弹窗中**先单击一下 `USB-SERIAL (COMx)` 这一行**（选中后高亮），再点“连接”；波特率 **115200**。
   - 如果“连接”按钮是灰色：说明还没有选中端口，先单击 COMx 那一行；
   - 如果仍打不开：关闭 SSCOM/XCOM/Arduino 等占用 COMx 的程序，拔插 USB-TTL 后重试。
4. 在记录仪上开始一次记录。PC 会实时收到 `P` 数据点并绘制散点，同时自动做线性拟合。
5. “清空”清空当前点；“导出 CSV”保存 `time_s,light_adc,t1,t2`。

> Web Serial 需要安全上下文。若直接双击 HTML 时提示不支持 Web Serial，请运行
> `start_server.bat`，再访问 `http://localhost:8000/serial_plot.html`。

## 串口协议

固件 USART1：PA9=TX，PA10=RX，**115200 8N1，无流控**。

```text
BEGIN,<T1>,<T2>\r\n
P,<秒>,<光照ADC>,<T1>,<T2>\r\n
END,<点数>,<总秒数>\r\n
```

示例：

```text
BEGIN,1556,3014
P,2,1430,1556,3014
P,4,1588,1556,3014
P,6,1710,1556,3014
END,3,6
```

- 开机日志（`[LightRecorder] ...`）会被工具忽略；
- 如果 PC 在记录开始后才连接，会从下一个 `P` 点开始画，仍可拟合；
- 阈值 T1/T2 在每条 `P` 中重复携带，PC 不依赖先收到 `BEGIN`。

## 拟合

工具对 `(秒, 光照ADC)` 做最小二乘线性拟合：

```text
y = a*x + b
```

显示斜率 `a`、截距 `b` 和 `R²`，并在图上画红色拟合线。T1/T2 用黄色虚线标出。

## 浏览器兼容

- Chrome / Edge 89+ 支持 Web Serial；
- Firefox / Safari 不支持；
- 需要允许浏览器访问串口；拔插 USB-TTL 后重新点“连接串口”。
