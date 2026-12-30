--TEST--
highlight_string() clears tokenizer errors
--FILE--
<?php

highlight_string('<?php /* never closed');

?>
--EXPECT--
<pre><code style="color: #000000"><span style="color: #0000BB">&lt;?php </span><span style="color: #FF8000">/* never closed</span></code></pre>
