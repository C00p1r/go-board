1. 安裝katago
   如果你的電腦是Windows x64，可以直接用這邊的檔案
   下載「katago.zip」解壓縮到 "C:\katago"
   點上方的路徑，輸入cmd打開命令視窗
   輸入這串指令：katago.exe genconfig -model kata1-b18c384nbt-s9791399168-d4261348054.bin.gz -output gtp_custom.cfg
   接下來會要做一些設定，除了第一個Rule要輸入chinese以外，其他都直接按Enter用預設就可以了

2. 把uart.c拖進"C:\katago"裡
   插上TTL線後確認連接埠是COM多少，修改#define COM_PORT "\\\\.\\COM?"，把?改成裝置管理員顯示的
   然後執行uart.c

3. Matlab部分(至少要接UART跟搖桿)
   把uart_and_joystick.txt裡面的程式碼複製到自己電腦上並啟動，應該就可以跑了。
