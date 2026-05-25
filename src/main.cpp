#include "controllers.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    StartController controller;
    controller.show();
    return app.exec();
}
