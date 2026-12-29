--TEST--
GH-26483 (array_unique() continues removing duplicates after a comparison has thrown)
--INI--
zend.exception_ignore_args=0
--FILE--
<?php

/* The first call happens while sorting, the second while removing duplicates. */
class ThrowsOnSecondCall {
    private int $calls = 0;

    public function __toString(): string {
        if (++$this->calls === 2) {
            throw new Exception('Second call');
        }
        return 'a';
    }
}

try {
    array_unique([new ThrowsOnSecondCall(), 'b', 'b'], SORT_REGULAR);
} catch (Exception $e) {
    echo $e->getMessage(), "\n";
    var_dump(count($e->getTrace()[1]['args'][0]));
}

?>
--EXPECT--
Second call
int(3)
