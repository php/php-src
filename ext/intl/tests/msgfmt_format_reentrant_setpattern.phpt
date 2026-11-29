--TEST--
MessageFormatter::format() handles re-entrant setPattern() and exceptions in __toString()
--EXTENSIONS--
intl
--FILE--
<?php

// Case 1: single argument - __toString() frees mf via setPattern() before mf->format()
$mf0 = new MessageFormatter('en_US', '{0}');
$o0 = new class($mf0) {
    public function __construct(private MessageFormatter $mf) {}
    public function __toString(): string {
        $this->mf->setPattern('[{0}]');
        return 'solo';
    }
};
var_dump($mf0->format([$o0]));

// Case 2: multiple arguments - __toString() destroys cached types and mf via setPattern()
$mf = new MessageFormatter('en_US', '{0} {1}');
$o1 = new class($mf) {
    public function __construct(private MessageFormatter $mf) {}
    public function __toString(): string {
        $this->mf->setPattern('{0} - {1}');
        return 'hello';
    }
};
var_dump($mf->format([$o1, 'world']));

// Case 3: __toString() mutates pattern to incompatible arg type
$mf2 = new MessageFormatter('en_US', '{0} {1}');
$o2 = new class($mf2) {
    public function __construct(private MessageFormatter $mf) {}
    public function __toString(): string {
        $this->mf->setPattern('{0,number} {1}');
        return 'hi';
    }
};
var_dump($mf2->format([$o2, 'world']));

// Case 4: __toString() throws an exception (stops processing remaining args)
$mf3 = new MessageFormatter('en_US', '{0} {1}');
$o3a = new class {
    public function __toString(): string {
        throw new RuntimeException('boom');
    }
};
$o3b = new class {
    public function __toString(): string {
        echo "should not run\n";
        return 'later';
    }
};
try {
    $mf3->format([$o3a, $o3b]);
} catch (RuntimeException $e) {
    echo "caught: " . $e->getMessage() . "\n";
}
?>
--EXPECT--
string(6) "[solo]"
string(13) "hello - world"
bool(false)
caught: boom
