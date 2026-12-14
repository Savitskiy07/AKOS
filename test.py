import socket
import subprocess as sp
import tempfile
import time
import re


def check(lines, cap, m, limit, n):
    inside, left, active = set(), set(), {}
    seen = {i: set() for i in range(1, n+1)}
    for index, line in enumerate(lines):
        num, who, event, hall, _ = line.split(' | ')
        assert int(num.split()[0]) == index
        i = int(who.split()[1])
        if event == 'вход':
            assert i not in inside | left
            inside.add(i)
        elif 'осмотра ' in event:
            r = int(event.split()[2])
            assert i in inside and 1 <= r <= m and r not in seen[i]
            if event.startswith('начало'):
                assert i not in active
                active[i] = r
                assert list(active.values()).count(r) <= limit
            else:
                assert active.pop(i) == r
                seen[i].add(r)
        elif event == 'выход':
            assert len(seen[i]) == m and i not in active
            inside.remove(i)
            left.add(i)
        assert len(inside) <= cap
    assert len(left) == n and not inside and not active
    assert 'день завершён' in lines[-1]


def run(cap, m, limit, n, strategy, monitors):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind(('127.0.0.1', 0))
        addr = sock.getsockname()
    children = []

    def launch(name, *args, out=sp.DEVNULL):
        proc = sp.Popen(['./'+name, *map(str, (*addr, *args))], stdout=out)
        children.append(proc)
        return proc

    with tempfile.TemporaryFile() as a, tempfile.TemporaryFile() as b:
        try:
            server = launch('server', cap, m, limit, n, out=sp.PIPE)
            assert server.stdout.readline()
            import threading
            threading.Thread(target=server.stdout.read, daemon=True).start()
            if monitors:
                first = launch('observer', out=a)
            if monitors == 2:
                second = launch('observer', out=b)
            groups = [launch('visitors', start, size, m, 0, 3, 18, strategy, start)
                      for start, size in [(1, n//2), (1+n//2, n-n//2)]]
            if monitors == 2:
                time.sleep(.25)
                second.terminate()
                second.wait()
                b.seek(0)
                offset = len(b.readlines())
                assert offset > 0 and server.poll() is None
                time.sleep(.15)
                second = launch('observer', offset, out=b)
            for p in groups:
                assert p.wait(timeout=30) == 0
            if monitors:
                assert first.wait(timeout=10) == 0
                a.seek(0)
                lines = a.read().decode().splitlines()
                check(lines, cap, m, limit, n)
                if monitors == 2:
                    assert second.wait(timeout=10) == 0
                    b.seek(0)
                    assert lines == b.read().decode().splitlines()
                    assert any('очередь' in x for x in lines)
                    assert any('ожидание' in x for x in lines)
                    print('resume', offset, 'events', len(lines))
            assert server.wait(timeout=8) == 0
            print('PASS', n, strategy, monitors)
        finally:
            for p in children:
                if p.poll() is None:
                    p.kill()
                p.wait()


run(1, 1, 1, 4, 'ordered', 0)
run(6, 4, 2, 20, 'random', 1)
run(10, 5, 1, 100, 'ordered', 2)
