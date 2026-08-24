"""Static contract checks for the owner/controller request handshake.

These checks intentionally do not instantiate the Windows controller.  A
published request can only be tested safely on Windows with a deliberately
forced process-fail-stop, so the source-level invariants are checked here:
there is no reusable Boolean pending state, zero is rejected before request
publication, and every post-publication wait failure is fail-stop.
"""

from pathlib import Path
import unittest


SOURCE = (
    Path(__file__).resolve().parents[1]
    / "src"
    / "OwnerThreadVehObserverWindows.cpp"
).read_text(encoding="utf-8")


class OwnerThreadVehRequestContractTests(unittest.TestCase):
    def _method(self, begin: str, end: str) -> str:
        start = SOURCE.index(begin)
        stop = SOURCE.index(end, start)
        return SOURCE[start:stop]

    def test_boolean_pending_aba_state_is_absent(self) -> None:
        self.assertNotIn("armPending_", SOURCE)
        self.assertNotIn("disarmPending_", SOURCE)
        self.assertNotIn("compare_exchange", self._method(
            "void WindowsOwnerThreadObserver::ControllerLoop()",
            "OperationResult WindowsOwnerThreadObserver::ControllerArm",
        ))

    def test_zero_timeout_is_rejected_before_publication(self) -> None:
        arm = self._method(
            "OperationResult WindowsOwnerThreadObserver::Arm(",
            "OperationResult WindowsOwnerThreadObserver::Disarm(",
        )
        disarm = self._method(
            "OperationResult WindowsOwnerThreadObserver::Disarm(",
            "DWORD WINAPI WindowsOwnerThreadObserver::ControllerEntry",
        )
        for method in (arm, disarm):
            self.assertIn("timeoutMilliseconds == 0u", method)
            self.assertLess(
                method.index("timeoutMilliseconds == 0u"),
                method.index("SignalObjectAndWait"),
            )
            self.assertEqual(method.count("::ResetEvent("), 1)
            self.assertLess(
                method.index("::ResetEvent("),
                method.index("::SignalObjectAndWait("),
            )
            self.assertIn("if (!::ResetEvent(", method)

    def test_published_wait_failure_is_fail_stop(self) -> None:
        arm = self._method(
            "OperationResult WindowsOwnerThreadObserver::Arm(",
            "OperationResult WindowsOwnerThreadObserver::Disarm(",
        )
        disarm = self._method(
            "OperationResult WindowsOwnerThreadObserver::Disarm(",
            "DWORD WINAPI WindowsOwnerThreadObserver::ControllerEntry",
        )
        for method, wait_name in ((arm, "armWait"), (disarm, "disarmWait")):
            wait_index = method.index(wait_name)
            failure_index = method.index(
                "if (" + wait_name + " != WAIT_OBJECT_0)", wait_index
            )
            self.assertIn("std::terminate();", method[failure_index:])

    def test_each_operation_has_one_kernel_request_wait(self) -> None:
        arm = self._method(
            "OperationResult WindowsOwnerThreadObserver::Arm(",
            "OperationResult WindowsOwnerThreadObserver::Disarm(",
        )
        disarm = self._method(
            "OperationResult WindowsOwnerThreadObserver::Disarm(",
            "DWORD WINAPI WindowsOwnerThreadObserver::ControllerEntry",
        )
        self.assertEqual(arm.count("::SignalObjectAndWait("), 1)
        self.assertEqual(disarm.count("::SignalObjectAndWait("), 1)


if __name__ == "__main__":
    unittest.main()
