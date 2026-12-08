--TEST--
msg_receive() does not read past the end of a message when unserializing
--EXTENSIONS--
sysvmsg
--FILE--
<?php

$queue = msg_get_queue(ftok(__FILE__, 't'), 0600);

/* The unserializer looks at the byte after "i:1" to find out whether the integer ends there. */
var_dump(msg_send($queue, 1, 'i:1', false));

/* Leaves "2345;" behind in the memory that msg_receive() then uses for its buffer. */
var_dump(msg_send($queue, 2, 'xxx2345;', false));

var_dump(msg_receive($queue, 1, $type, 3, $message, true, MSG_IPC_NOWAIT));
var_dump($message);

var_dump(msg_remove_queue($queue));

?>
--EXPECTF--
bool(true)
bool(true)

Warning: msg_receive(): Message corrupted in %s on line %d
bool(false)
bool(false)
bool(true)
