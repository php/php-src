--TEST--
GC 054: Re-root live loop tmpvars when a GC destructor throws an exception
--FILE--
<?php

// Cyclic garbage whose destructor throws during GC.
$dtor = new class {
    public $self;
    public function __destruct() {
        throw new Exception();
    }
};
$dtor->self = $dtor;
unset($dtor);

// Self-referencing array that will leak if not re-rooted after GC.
$arr = [];
$arr[] = &$arr;

$limit = gc_status()['threshold'];

try {
    foreach ($arr as $v) {
        // Only the foreach loop tmpvar keeps $arr alive now.
        unset($arr, $v);

        // Fill the 10k root buffer to trigger GC directly from this user frame.
        $keep = [];
        for ($i = 0; $i < $limit; $i++) {
            $a = new stdClass();
            $keep[] = $a;
        }
    }
} catch (Exception) {
}

// $arr must have been re-rooted and collected here (0 means $arr leaked).
var_dump(gc_collect_cycles());
?>
--EXPECT--
int(1)
