import time
from socket import *

serverName = '192.168.1.2'
serverPort = 12000

clientSocket = socket(AF_INET, SOCK_STREAM)
clientSocket.connect((serverName,serverPort))

sentence = "temperature"
clientSocket.send(sentence.encode())

modifiedSentence = clientSocket.recv(1024)
modifiedSentence2 = clientSocket.recv(1024)
print ('From Server:', modifiedSentence.decode())
print ('From Server:', modifiedSentence2.decode())

time.sleep (1)
#clientSocket.close()
