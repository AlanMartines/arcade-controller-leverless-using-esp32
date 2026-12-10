#include "usb_timing.h"

void UsbTiming::reset() {
  press_.reset();
  release_.reset();
  pollInterval_.reset();
  isrToTask_.reset();
  head_ = count_ = 0;
  armSeq_ = doneSeq_ = isrSeq_ = 0;
  lost_ = 0;
  havePrevDone_ = false;
  prevDoneUs_ = windowStartUs_ = windowCount_ = pollsPerSecond_ = 0;
}

void UsbTiming::onArmed(uint32_t scanUs, bool measured, bool isPress) {
  ++armSeq_;
  if (!measured) return;
  if (count_ == kPending) {  // fila cheia: descarta a mais velha
    head_ = static_cast<uint8_t>((head_ + 1) & (kPending - 1));
    --count_;
    ++lost_;
  }
  pending_[(head_ + count_) & (kPending - 1)] = {armSeq_, scanUs, isPress};
  ++count_;
}

void UsbTiming::onIsrComplete(uint32_t nowUs) {
  ++isrSeq_;
  isrUs_[isrSeq_ & (kIsrRing - 1)] = nowUs;
}

void UsbTiming::onComplete(uint32_t nowUs) {
  ++doneSeq_;

  // Polling: intervalo entre conclusões e conclusões por segundo.
  if (havePrevDone_) {
    pollInterval_.add(nowUs - prevDoneUs_);
  } else {
    windowStartUs_ = nowUs;
    windowCount_ = 0;
  }
  havePrevDone_ = true;
  prevDoneUs_ = nowUs;
  ++windowCount_;
  const uint32_t elapsed = nowUs - windowStartUs_;
  if (elapsed >= 1000000u) {
    pollsPerSecond_ = static_cast<uint32_t>(static_cast<uint64_t>(windowCount_ - 1) * 1000000u / elapsed);
    windowStartUs_ = nowUs;
    windowCount_ = 1;
  }

  // ISR -> tarefa: a marca da ISR de mesma ordem, se ainda estiver no anel.
  const uint32_t ahead = isrSeq_ - doneSeq_;  // ISRs já vistas além desta
  if (static_cast<int32_t>(ahead) >= 0 && ahead < kIsrRing)
    isrToTask_.add(nowUs - isrUs_[doneSeq_ & (kIsrRing - 1)]);

  // Varredura -> conclusão: só o envio de mesmo número.
  while (count_ > 0) {
    const Pending& p = pending_[head_];
    const int32_t d = static_cast<int32_t>(p.seq - doneSeq_);
    if (d > 0) break;  // ainda não chegou a vez dele
    head_ = static_cast<uint8_t>((head_ + 1) & (kPending - 1));
    --count_;
    if (d < 0) {  // conclusão dele se perdeu (reset do barramento...)
      ++lost_;
      continue;
    }
    (p.isPress ? press_ : release_).add(nowUs - p.scanUs);
    break;
  }
}
