import struct, sys
data=open(sys.argv[1],'rb').read(); base=int(sys.argv[3],16)
n=len(data)//256; out=bytearray()
for i in range(n):
    payload=data[i*256:(i+1)*256]
    hdr=struct.pack('<IIIIIIII',0x0A324655,0x9E5D5157,0x2000,base+i*256,256,i,n,0xe48bff56)
    out+=hdr+payload+b'\x00'*(476-256)+struct.pack('<I',0x0AB16F30)
open(sys.argv[2],'wb').write(out); print(n,'blocks')
