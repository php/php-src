--TEST--
GH-26100 (Named subpatterns table created after the pcre request shutdown)
--CREDITS--
br1p4v3s1
--FILE--
<?php
class W {
    public $context;
    function stream_open($path, $mode, $options, &$opened_path) { return true; }
    function stream_close() {
        preg_match('/(?<n>a)?b/', 'ab', $m);
        var_dump($m['n']);
        echo preg_replace_callback('/(?<o>b)/', fn($m) => '[' . $m['o'] . ']', 'abb'), PHP_EOL;
    }
}
stream_wrapper_register('foo', 'W');
$h = fopen('foo://bar', 'r');
echo 'done', PHP_EOL;
?>
--EXPECT--
done
string(1) "a"
a[b][b]
