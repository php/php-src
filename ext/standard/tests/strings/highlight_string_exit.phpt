--TEST--
highlight_string() does not discard exit()
--FILE--
<?php

ob_start(function (string $buffer) {
    static $exited = false;
    if (!$exited) {
        $exited = true;
        exit();
    }
    return $buffer;
}, 1);

highlight_string('<?php 1;');

echo "\nNot reached\n";

?>
--EXPECT--
<pre><code style="color: #000000"><span style="color: #0000BB">&lt;?php 1</span><span style="color: #007700">;</span></code></pre>
