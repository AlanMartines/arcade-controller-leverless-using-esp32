#include "usb_timing.h"

void UsbTiming::reset() {
  press_.reset();
  release_.reset();
  pollInterval_.reset();
  isrToTask_.reset();
  head_ = count_ = 0;
  armSeq_ = doneSeq_ = 0;
  lost_ = 0;
  // A ISR e a tarefa voltam juntas a zero (tudo na mesma seção crítica).
  hookXfers_ = hookSetups_ = hookLastXferUs_ = 0;
  seenXfers_ = seenSetups_ = 0;
  havePrevDone_ = false;
  prevDoneUs_ = windowStartUs_ = windowCount_ = pollsPerSecond_ = 0;
}

void UsbTiming::onArmed(uint32_t scanUs, bool measured, bool isPress) {
  // A-P2.13: mais conclusões que envios (uma conclusão extra, de outro
  // relatório) deixariam toda amostra seguinte "perdida" até o próximo
  // reset(). Ressincroniza: o próximo envio continua depois da última
  // conclusão (os pendentes já foram descartados por onComplete).
  if (static_cast<int32_t>(doneSeq_ - armSeq_) > 0) armSeq_ = doneSeq_;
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

bool UsbTiming::onHookXfer(uint32_t nowUs) {
  hookLastXferUs_ = nowUs;
  ++hookXfers_;
  return hookSetups_ == seenSetups_;
}

void UsbTiming::onHookSetup() { ++hookSetups_; }

void UsbTiming::onComplete(uint32_t nowUs, bool sampleIsr) {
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

  // ISR -> tarefa: só a janela com um fim de transferência e nenhum SETUP.
  const bool isrValid = hookXfers_ - seenXfers_ == 1 && hookSetups_ == seenSetups_;
  if (isrValid && sampleIsr) isrToTask_.add(nowUs - hookLastXferUs_);
  seenXfers_ = hookXfers_;
  seenSetups_ = hookSetups_;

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

uint32_t ChangeClock::see(bool changed, uint32_t scanUs) {
  if (!changed) {
    pending_ = false;  // voltou ao que já foi entregue: nada pendente
    return scanUs;
  }
  if (!pending_) {
    pending_ = true;
    sinceUs_ = scanUs;
  }
  return sinceUs_;
}
