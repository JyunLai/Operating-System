啟動docker：
docker compose up -d
切換到工作目錄：
cd /home/ubuntu
進入container：
docker exec -it hw1-main-1 /bin/bash
結束docker：
docker compose down
退出QEMU：
ctrl+a, x