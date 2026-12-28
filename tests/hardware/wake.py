"""Wake only the disposable QEMU guest after its ACPI suspend event."""
import json
import socket
import sys
import time

with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as client:
    client.settimeout(55)
    for _ in range(100):
        try:
            client.connect(sys.argv[1])
            break
        except (FileNotFoundError, ConnectionRefusedError):
            time.sleep(0.05)
    with client.makefile('rb') as stream:
        assert 'QMP' in json.loads(stream.readline())
        client.sendall(b'{"execute":"qmp_capabilities"}\n')
        suspended = False
        for line in stream:
            message = json.loads(line)
            if 'error' in message:
                raise RuntimeError(message)
            if message.get('event') == 'SUSPEND':
                suspended = True
                time.sleep(3)
                client.sendall(b'{"execute":"system_wakeup"}\n')
            if suspended and message.get('event') == 'WAKEUP':
                print('PASS QEMU observed SUSPEND and WAKEUP')
                break
        else:
            raise RuntimeError('Guest did not complete an ACPI suspend/resume cycle')
