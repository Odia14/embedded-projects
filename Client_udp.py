
from socket import *

serverName = '192.168.1.2'
serverPort = 12001

clientSocket = socket(AF_INET, SOCK_DGRAM)

message = input('Temperature?')

clientSocket.sendto(message.encode(), (serverName, serverPort))
modifiedMessage, serverAddress = clientSocket.recvfrom(2048)

print (modifiedMessage.decode())

clientSocket.close()
