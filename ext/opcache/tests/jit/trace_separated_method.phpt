--TEST--
Tracing JIT must not confuse inherited methods copied by different processes
--EXTENSIONS--
opcache
pcntl
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=tracing
opcache.jit_buffer_size=64M
--FILE--
<?php
enum Kind { case A; }

interface HasName {
    public function name(): string;
    public function kind(): UnitEnum;
}

class BaseA {
    public function name(): string { return 'A'; }
}

class BaseB {
    public function name(): string { return 'B'; }
}

function test($object) {
    for ($i = 0; $i < 1000; $i++) {
        $name = $object->name();
    }
    var_dump($name);
}

$pid = pcntl_fork();
if ($pid === -1) {
    echo "pcntl_fork() failed\n";
    exit(1);
}

// The enum in the signature check keeps both classes out of the inheritance
// cache, so each process makes its own copy of the inherited name(). Both copies
// get the same address, so a trace must not identify the method by that address.
if ($pid === 0) {
    class ChildA extends BaseA implements HasName {
        public function kind(): Kind { return Kind::A; }
    }
    test(new ChildA);
} else {
    pcntl_waitpid($pid, $status);
    class ChildB extends BaseB implements HasName {
        public function kind(): Kind { return Kind::A; }
    }
    test(new ChildB);
}
?>
--EXPECT--
string(1) "A"
string(1) "B"
