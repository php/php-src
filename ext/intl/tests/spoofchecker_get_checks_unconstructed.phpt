--TEST--
Spoofchecker::getChecks() rejects an unconstructed object
--EXTENSIONS--
intl
--FILE--
<?php
$checker = new class extends Spoofchecker {
    public function __construct() {}
};

try {
    $checker->getChecks();
} catch (Error $e) {
    echo $e->getMessage(), "\n";
}
?>
--EXPECT--
Found unconstructed Spoofchecker
