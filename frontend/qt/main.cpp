#include "emu98/machine.hpp"
#include <QApplication>
#include <QFileDialog>
#include <QFile>
#include <QImage>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QStatusBar>
#include <QPixmap>
#include <memory>
using namespace emu98;
int main(int argc,char**argv){QApplication app(argc,argv);QString path=argc>1?QString::fromLocal8Bit(argv[1]):QFileDialog::getOpenFileName(nullptr,"Open owned full flash dump",{},"Flash (*.bin *.BIN);;All files (*)");if(path.isEmpty())return 0;QFile file(path);if(!file.open(QIODevice::ReadOnly)||file.size()!=gii_sh4a.flash_bytes){QMessageBox::critical(nullptr,"Emu98","Expected a readable 4 MiB flash dump");return 1;}auto bytes=file.readAll();std::unique_ptr<Machine> m;try{m=std::make_unique<Machine>(std::span(reinterpret_cast<const u8*>(bytes.constData()),std::size_t(bytes.size())));}catch(const std::exception&e){QMessageBox::critical(nullptr,"Emu98",QString::fromUtf8(e.what()));return 1;}
QMainWindow win;win.setWindowTitle("Emu98 — SH4A research preview");auto* base=new QWidget;auto* layout=new QVBoxLayout(base);auto* lcd=new QLabel;lcd->setMinimumSize(384,192);lcd->setAlignment(Qt::AlignCenter);layout->addWidget(lcd);auto* keys=new QGridLayout;layout->addLayout(keys);const char* names[]={"F1","F2","F3","F4","F5","F6","SHIFT","ALPHA","OPTN","VARS","MENU","EXIT","LEFT","UP","DOWN","RIGHT","DEL","AC/ON","7","8","9","/","(",")","4","5","6","*","^","STORE","1","2","3","-","+","EXE","0",".","EXP","NEG","FRAC","FD"};for(int i=0;i<int(std::size(names));++i){auto* button=new QPushButton(names[i]);keys->addWidget(button,i/6,i%6);QObject::connect(button,&QPushButton::clicked,[&,i]{m->key(names[i]);});}win.setCentralWidget(base);QTimer timer;QObject::connect(&timer,&QTimer::timeout,[&]{try{m->run(500000);QImage img(128,64,QImage::Format_RGB32);for(int y=0;y<64;++y)for(int x=0;x<128;++x)img.setPixel(x,y,(m->lcd[y*16+x/8]&(128>>(x%8)))?qRgb(22,30,22):qRgb(211,220,196));lcd->setPixmap(QPixmap::fromImage(img.scaled(lcd->size(),Qt::KeepAspectRatio,Qt::FastTransformation)));win.statusBar()->showMessage(QString("Cycles: %1").arg(qulonglong(m->cpu.cycles)));}catch(const std::exception&e){timer.stop();win.statusBar()->showMessage(QString::fromUtf8(e.what()));}});timer.start(16);win.show();return app.exec();}
