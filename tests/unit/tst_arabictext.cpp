#include <QtTest>
#include "core/arabictext.h"

class TstArabicText : public QObject {
  Q_OBJECT
private slots:
  void alefFormsMatch() {
    QVERIFY(ArabicText::contains(QString::fromUtf8("مرحباً يا أحمد"), QString::fromUtf8("احمد")));
    QVERIFY(ArabicText::contains(QString::fromUtf8("احمد"), QString::fromUtf8("أحمد")));
    QVERIFY(ArabicText::contains(QString::fromUtf8("إبراهيم"), QString::fromUtf8("ابراهيم")));
    QVERIFY(ArabicText::contains(QString::fromUtf8("آمنة"), QString::fromUtf8("امنه")));
  }
  void diacriticsAndTatweelIgnored() {
    QVERIFY(ArabicText::contains(QString::fromUtf8("مُحَمَّد"), QString::fromUtf8("محمد")));
    QVERIFY(ArabicText::contains(QString::fromUtf8("مـــحمد"), QString::fromUtf8("محمد")));
  }
  void tehMarbutaYehAndHamza() {
    QVERIFY(ArabicText::contains(QString::fromUtf8("المدرسة"), QString::fromUtf8("مدرسه")));
    QVERIFY(ArabicText::contains(QString::fromUtf8("على"), QString::fromUtf8("علي")));
    QVERIFY(ArabicText::contains(QString::fromUtf8("مسؤول"), QString::fromUtf8("مسوول")));
    QVERIFY(ArabicText::contains(QString::fromUtf8("رئيس"), QString::fromUtf8("رييس")));
  }
  void digitsAreUnified() {
    QVERIFY(ArabicText::contains(QString::fromUtf8("الغرفة ١٢٣"), "123"));
    QVERIFY(ArabicText::contains("room 45", QString::fromUtf8("٤٥")));
  }
  void latinStillCaseInsensitive() {
    QVERIFY(ArabicText::contains("Sara Mohamed", "sara"));
    QVERIFY(!ArabicText::contains("Sara", "xyz"));
  }
  void differentWordsDoNotMatch() {
    QVERIFY(!ArabicText::contains(QString::fromUtf8("خالد"), QString::fromUtf8("سارة")));
    QVERIFY(!ArabicText::contains(QString::fromUtf8("احمد"), QString::fromUtf8("محمد")));
  }
  void emptyNeedleMatchesAndShownTextUntouched() {
    QVERIFY(ArabicText::contains(QString::fromUtf8("أي شيء"), QString()));
    QCOMPARE(ArabicText::fold(QString::fromUtf8("أ")), QString::fromUtf8("ا"));
  }
};
QTEST_MAIN(TstArabicText)
#include "tst_arabictext.moc"
