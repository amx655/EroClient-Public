import unittest
from server import Registry


class TestPresence(unittest.TestCase):
    def test_conflict_expiry(self):
        registry = Registry()
        a = dict(session="a"*64, room="b"*64, query="b"*64, proof="c"*64, slot=1)
        self.assertEqual(registry.beat(a, 0), "1 1 1 1 " + a["proof"])
        self.assertRaises(BlockingIOError, registry.beat, a, 1)
        self.assertEqual(registry.beat(dict(a, session="d"*64), 2), "1 1 0")
        self.assertEqual(registry.beat(a, 20), "1 1 0")
        self.assertEqual(registry.beat(a, 63), "1 1 1 1 " + a["proof"])
        self.assertRaises(ValueError, registry.beat, dict(a, slot=64), 75)
        self.assertRaises(ValueError, registry.beat, dict(a, nick="private"), 80)
        registry.expire(123)
        self.assertFalse(registry.sessions)

    def test_lobby(self):
        registry = Registry()
        a = dict(session="a"*64, room="", query="", proof="", slot=-1)
        self.assertEqual(registry.beat(a, 0), "1 0 0")
        self.assertEqual(registry.beat(a, 20), "1 0 0")
