import unittest
from unittest.mock import Mock
from bridge import dispatch, display

ID = "a" * 36


class Tests(unittest.TestCase):
    def setUp(self):
        self.cli = Mock(return_value=[{"threadId": ID, "title": "test"}])

    def test_read_only(self):
        self.assertIn("Read-only", dispatch("send " + ID + " test", self.cli, False))
        self.cli.assert_not_called()

    def test_scope(self):
        self.assertIn("Unknown", dispatch("send " + "b"*36 + " hi", self.cli, True))
        self.cli.assert_called_once_with("list")

    def test_send(self):
        dispatch("send " + ID + " hello & echo", self.cli, True)
        self.cli.assert_called_with("send", ID, "-", message="hello & echo")

    def test_display(self):
        self.assertNotIn("\x1b", display("\x1b[33m"))
        self.assertLessEqual(max(map(len, display("x"*500).splitlines())), 48)

    def test_show(self):
        self.cli.side_effect = [self.cli.return_value, {
            "thread": {"status": "idle"}, "messages": [{"role": "user", "text": "Hi"}]}]
        self.assertEqual(dispatch("show " + ID, self.cli, False), "idle\n\nUSER\nHi")
